package exact.modules.exact_bluetooth

import android.bluetooth.BluetoothGattCharacteristic.PROPERTY_INDICATE
import android.bluetooth.BluetoothGattCharacteristic.PROPERTY_NOTIFY
import android.bluetooth.BluetoothGattCharacteristic.PROPERTY_READ
import exact.android.ExactCallFailure
import java.util.UUID
import kotlin.coroutines.*

private class Sensor : Radio {
    val scans = mutableListOf<Set<UUID>>()
    val connections = mutableListOf<LinkEvents>()
    val sent = mutableListOf<Command>()
    val devices = mutableListOf<Any>()
    var status = "on"
    var closed = 0
    lateinit var events: RadioEvents
    override fun refresh() = events.state(status)
    override fun start(events: RadioEvents) {
        this.events = events
        refresh()
    }
    override fun scan(services: Set<UUID>) { scans.add(services) }
    override fun connect(device: Any, events: LinkEvents): Connection {
        devices.add(device)
        connections.add(events)
        return object : Connection {
            override fun send(command: Command) { sent.add(command) }
            override fun close() { closed++ }
        }
    }
    override fun close() {}
}

private class Answer<T>(body: suspend () -> T) : Continuation<T> {
    override val context = EmptyCoroutineContext
    var result: Result<T>? = null
    init { body.startCoroutine(this) }
    override fun resumeWith(result: Result<T>) {
        check(this.result == null)
        this.result = result
    }
    fun failed(code: String) = check((result?.exceptionOrNull() as? ExactCallFailure)?.code == code)
}

fun main() {
    check(notificationMode(PROPERTY_READ) == null)
    check(notificationMode(PROPERTY_INDICATE) == PROPERTY_INDICATE)
    check(notificationMode(PROPERTY_NOTIFY or PROPERTY_INDICATE) == PROPERTY_NOTIFY)
    val sensor = Sensor()
    val timers = mutableListOf<() -> Unit>()
    val central = Central(sensor) { callback -> timers.add(callback) }
    val key = Attribute("180D", "2A37")
    check(key == Attribute("0000180d-0000-1000-8000-00805f9b34fb", "2a37"))
    val states = central.state()
    check(Answer { states.next() }.result!!.getOrThrow().status == "on")
    val empty = central.scan(emptyList())
    Answer { empty.next() }.failed("InvalidServices")
    val blocked = central.scan(listOf("180D"))
    sensor.events.scanFailed("LocationDisabled")
    Answer { blocked.next() }.result!!.getOrThrow()
    Answer { blocked.next() }.failed("LocationDisabled")
    check(sensor.scans.last().isEmpty())
    val scan = central.scan(listOf("180D"))
    check(sensor.scans.last() == setOf(key.service))
    sensor.events.found("strap", "Band", -51, setOf(key.service))
    val id = Answer { scan.next() }.result!!.getOrThrow().devices.single().id
    scan.close()
    check(sensor.scans.last().isEmpty())
    fun read() = central.notifications(id, "180D", "2A37")
    val a = read()
    val b = read()
    val first = sensor.connections.single()
    check(sensor.devices.single() == "strap")
    check(sensor.sent.single() == Command.Notify(key, true))
    first.done()
    for (n in listOf(72, 72, 73)) first.packet(key, byteArrayOf(0, n.toByte()))
    first.failed("Disconnected")
    for (reader in listOf(a, b)) {
        val packets = List(3) { Answer { reader.next() }.result!!.getOrThrow() }
        check(packets.map { it.value } == listOf("0048", "0048", "0049"))
        check(packets.map { it.sequence } == listOf(1L, 2L, 3L))
        Answer { reader.next() }.failed("Disconnected")
    }
    val burst = read()
    check(sensor.closed == 1 && sensor.connections.size == 2)
    first.failed("Disconnected")
    val second = sensor.connections.last()
    second.done()
    repeat(33) { second.packet(key, byteArrayOf(1)) }
    repeat(32) { check(Answer { burst.next() }.result!!.getOrThrow().sequence == it + 1L) }
    Answer { burst.next() }.failed("OverflowError")
    val live = read()
    sensor.events.state("unauthorized")
    Answer { live.next() }.failed("PermissionDenied")
    check(Answer { states.next() }.result!!.getOrThrow().status == "unauthorized")
    sensor.events.state("on")
    fun write(value: String) = Answer { central.write(id, "180D", "2A39", value) }
    val concurrent = read()
    val link = sensor.connections.last()
    link.done()
    val history = Answer { central.write(id, "FF00", "FF01", "01") }
    check(sensor.connections.last() === link && sensor.sent.last().key == Attribute("FF00", "FF01"))
    link.packet(key, byteArrayOf(0, 72))
    check(Answer { concurrent.next() }.result!!.getOrThrow().value == "0048")
    check(history.result == null)
    link.done()
    check(history.result!!.getOrThrow())
    concurrent.close()
    check(sensor.sent.last() == Command.Notify(key, false))
    link.done()
    val one = write("01")
    val two = write("02")
    check(one.result == null && two.result == null)
    check((sensor.sent.last() as Command.Write).bytes.single() == 1.toByte())
    sensor.connections.last().done()
    check(one.result!!.getOrThrow() && two.result == null)
    check((sensor.sent.last() as Command.Write).bytes.single() == 2.toByte())
    sensor.connections.last().failed("Disconnected")
    two.failed("Disconnected")
    val slow = write("03")
    timers.toList().forEach { it() }
    slow.failed("Timeout")
    val shared = read()
    val other = read()
    val before = sensor.closed
    sensor.connections.last().done()
    shared.close()
    check(sensor.closed == before)
    other.close()
    check(sensor.sent.last() == Command.Notify(key, false))
    sensor.connections.last().done()
    check(sensor.closed == before + 1)

    // A crowd past the 128 listed devices leaves the listed and the used IDs valid.
    val busy = central.scan(listOf("180D"))
    repeat(300) { sensor.events.found(it, "", -70, setOf(key.service)) }
    val listed = Answer { busy.next() }.result!!.getOrThrow().devices
    check(listed.size == 128)
    for ((name, device) in listOf(listed.first().id to 0, listed.last().id to 127, id to "strap")) {
        val reader = central.notifications(name, "180D", "2A37")
        check(sensor.devices.last() == device)
        sensor.connections.last().failed("Disconnected")
        Answer { reader.next() }.failed("Disconnected")
    }

    var asked = 0
    fun request(grant: Boolean) = Answer {
        central.request {
            asked++
            if (grant) sensor.status = "on"
        }
    }.result!!.getOrThrow()
    sensor.status = "unsupported"
    check(!request(true) && asked == 0)
    sensor.status = "unauthorized"
    val interrupted = Answer { central.request { throw SecurityException("Permission request interrupted") } }
    check(!interrupted.result!!.getOrThrow())
    check(Answer { states.next() }.result!!.getOrThrow().status == "unauthorized")
    check(!request(false) && request(true) && asked == 2)
    check(request(true) && asked == 2)
    central.close()
}
