package exact.modules.exact_bluetooth

import exact.android.ExactCallFailure
import java.util.UUID
import kotlin.coroutines.Continuation
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlin.coroutines.suspendCoroutine

private fun failure(code: String) = ExactCallFailure(code, when (code) {
    "InvalidServices" -> "Supply one or more Bluetooth service UUIDs."
    "InvalidUUID" -> "Use a short or full Bluetooth UUID."
    "InvalidValue" -> "Supply an even number of hexadecimal digits."
    "LocationDisabled" -> "Turn on Location in Android settings and scan again."
    "PermissionDenied" -> "Allow Bluetooth access before scanning."
    "OverflowError" -> "Readings were lost. Request the batch again."
    else -> "Check the peripheral and reconnect."
})

private fun uuid(value: String): UUID {
    val text = when (value.length) {
        4, 8 -> value.padStart(8, '0') + "-0000-1000-8000-00805f9b34fb"
        else -> value
    }
    return runCatching { UUID.fromString(text) }.getOrNull()?.takeIf {
        it.toString().equals(text, ignoreCase = true)
    } ?: throw failure("InvalidUUID")
}

internal data class Attribute(val service: UUID, val characteristic: UUID) {
    constructor(service: String, characteristic: String) : this(uuid(service), uuid(characteristic))
}

internal sealed class Command(val key: Attribute) {
    data class Notify(val target: Attribute, val enable: Boolean) : Command(target)
    class Write(key: Attribute, val bytes: ByteArray, val reply: Continuation<Boolean>) : Command(key)
}

internal interface Radio : AutoCloseable {
    fun start(events: RadioEvents)
    fun refresh()
    fun scan(services: Set<UUID>)
    fun connect(device: Any, events: LinkEvents): Connection
}

internal interface RadioEvents {
    fun state(status: String)
    fun found(device: Any, name: String, rssi: Long, services: Set<UUID>)
    fun scanFailed(code: String)
}

internal interface Connection : AutoCloseable {
    fun send(command: Command)
}

internal interface LinkEvents {
    fun done()
    fun packet(key: Attribute, bytes: ByteArray)
    fun failed(code: String)
}

// A terminal error follows every accepted value, including the tail of a full queue.
internal class Reader<T>(private val capacity: Int = 1, private val detach: (Reader<T>) -> Unit) {
    private val items = ArrayDeque<T>()
    private var waiting: Continuation<T>? = null
    private var error: ExactCallFailure? = null

    fun offer(item: T) {
        if (error != null) return
        val receiver = waiting
        waiting = null
        if (receiver != null) return receiver.resume(item)
        if (items.size == capacity) {
            if (capacity > 1) return finish("OverflowError")
            items.removeFirst()
        }
        items.addLast(item)
    }

    suspend fun next(): T {
        if (items.isNotEmpty()) return items.removeFirst()
        error?.let { throw it }
        return suspendCoroutine { waiting = it }
    }

    fun close() = finish("Cancelled")

    fun finish(code: String) {
        if (error != null) return
        val cause = failure(code)
        error = cause
        detach(this)
        val receiver = waiting
        waiting = null
        receiver?.resumeWithException(cause)
    }
}

internal class Central(
    private val radio: Radio,
    private val deadline: (() -> Unit) -> Unit,
) : AutoCloseable, RadioEvents {
    private val states = mutableSetOf<Reader<BluetoothState>>()
    private val links = mutableMapOf<String, Link>()
    private class Search(val services: Set<UUID>) {
        val devices = linkedMapOf<String, Peripheral>()
    }
    private class Known(val device: Any) {
        val id = UUID.randomUUID().toString()
        var chosen = false
    }
    private val known = mutableListOf<Known>()
    private val scans = mutableMapOf<Reader<ScanResult>, Search>()
    private var filters = emptySet<UUID>()
    private var status = "unsupported"

    init { radio.start(this) }

    suspend fun request(ask: suspend () -> Unit): Boolean {
        radio.refresh()
        if (status == "unauthorized") {
            try {
                ask()
            } catch (_: SecurityException) {
                return false
            } finally {
                radio.refresh()
            }
        }
        return status != "unsupported" && status != "unauthorized"
    }

    fun state() = Reader<BluetoothState> { states.remove(it) }.also {
        states.add(it)
        it.offer(BluetoothState(status))
    }

    private fun reason() = if (status == "unauthorized") "PermissionDenied" else "Disconnected"

    override fun state(status: String) {
        if (this.status == status) return
        this.status = status
        states.toList().forEach { it.offer(BluetoothState(status)) }
        if (status != "on") {
            scanFailed(reason())
            links.values.toList().forEach { it.failed(reason()) }
        }
    }

    private fun update() {
        val next = scans.values.flatMap { it.services }.toSet()
        if (filters == next) return
        filters = next
        radio.scan(next)
    }

    fun scan(services: List<String>): Reader<ScanResult> {
        val reader = Reader<ScanResult> { if (scans.remove(it) != null) update() }
        val ids = runCatching { services.map(::uuid).toSet() }.getOrNull()
        when {
            ids.isNullOrEmpty() -> reader.finish("InvalidServices")
            status != "on" -> reader.finish(reason())
            else -> {
                scans[reader] = Search(ids)
                reader.offer(ScanResult(emptyList()))
                update()
            }
        }
        return reader
    }

    override fun scanFailed(code: String) = scans.keys.toList().forEach { it.finish(code) }

    // Past 128 devices, forget the oldest that no scan lists and no reader or write has used.
    private fun remember(device: Any): String {
        if (known.size >= 128) {
            known.firstOrNull { old -> !old.chosen && scans.values.none { old.id in it.devices } }?.let(known::remove)
        }
        return Known(device).also(known::add).id
    }

    override fun found(device: Any, name: String, rssi: Long, services: Set<UUID>) {
        var id = known.firstOrNull { it.device == device }?.id
        for ((reader, search) in scans.toMap()) {
            if (!services.any { it in search.services }) continue
            val devices = search.devices
            if (devices.size == 128 && id !in devices) continue
            val key = id ?: remember(device).also { id = it }
            val peripheral = Peripheral(id = key, name = name, rssi = rssi)
            if (devices.put(key, peripheral) != peripheral) reader.offer(ScanResult(devices.values.toList()))
        }
    }

    fun notifications(id: String, service: String, characteristic: String): Reader<Packet> {
        val key = Attribute(service, characteristic)
        val reader = Reader<Packet>(32) { links[id]?.remove(key, it) }
        if (status != "on") reader.finish(reason())
        else links.getOrPut(id) { Link(id) }.add(key, reader)
        return reader
    }

    suspend fun write(id: String, service: String, characteristic: String, value: String): Boolean {
        if (status != "on") throw failure(reason())
        val key = Attribute(service, characteristic)
        if (value.length !in 2..1024 || value.length % 2 != 0 || value.any { it !in "0123456789ABCDEFabcdef" }) {
            throw failure("InvalidValue")
        }
        val bytes = ByteArray(value.length / 2) { value.substring(it * 2, it * 2 + 2).toInt(16).toByte() }
        return suspendCoroutine { links.getOrPut(id) { Link(id) }.push(Command.Write(key, bytes, it)) }
    }

    private inner class Link(val id: String) : LinkEvents {
        val readers = mutableMapOf<Attribute, MutableMap<Reader<Packet>, Long>>()
        val pending = ArrayDeque<Command>()
        var connection: Connection? = null

        fun add(key: Attribute, reader: Reader<Packet>) {
            val group = readers.getOrPut(key) { mutableMapOf() }
            group[reader] = 0L
            if (group.size == 1) push(Command.Notify(key, true))
        }

        fun remove(key: Attribute, reader: Reader<Packet>) {
            val group = readers[key] ?: return
            if (group.remove(reader) == null || group.isNotEmpty()) return
            readers.remove(key)
            if (readers.isEmpty() && pending.isNotEmpty() && pending.none { it is Command.Write }) failed("Cancelled")
            else push(Command.Notify(key, false))
        }

        fun push(command: Command) {
            pending.addLast(command)
            deadline { if (pending.any { it === command }) failed("Timeout") }
            if (pending.size == 1) send()
        }

        private fun send() {
            val command = pending.firstOrNull()
            if (command == null) {
                if (readers.isEmpty()) failed("Cancelled")
                return
            }
            try {
                if (connection == null) known.firstOrNull { it.id == id }?.let {
                    it.chosen = true
                    connection = radio.connect(it.device, this)
                }
                connection?.send(command) ?: failed("Disconnected")
            } catch (_: SecurityException) {
                state("unauthorized")
            }
        }

        override fun done() {
            if (links[id] !== this || pending.isEmpty()) return
            val command = pending.removeFirst()
            send()
            if (command is Command.Write) command.reply.resume(true)
        }

        override fun packet(key: Attribute, bytes: ByteArray) {
            val group = readers[key] ?: return
            val value = bytes.joinToString("") { (it.toInt() and 255).toString(16).padStart(2, '0') }
            for (reader in group.keys.toList()) {
                val sequence = (group[reader] ?: continue) + 1
                group[reader] = sequence
                reader.offer(Packet(sequence = sequence, value = value))
            }
        }

        override fun failed(code: String) {
            if (links[id] !== this) return
            links.remove(id)
            connection?.close()
            val waiting = pending.filterIsInstance<Command.Write>()
            pending.clear()
            val all = readers.values.flatMap { it.keys }
            readers.clear()
            all.forEach { it.finish(code) }
            waiting.forEach { it.reply.resumeWithException(failure(code)) }
        }
    }

    override fun close() {
        scanFailed("Cancelled")
        links.values.toList().forEach { it.failed("Cancelled") }
        states.toList().forEach { it.close() }
        radio.close()
    }
}
