package exact.android

import android.os.SystemClock
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.Executor
import java.util.concurrent.Executors
import java.util.concurrent.ScheduledFuture
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException

/** What the reader uses of the activity. */
internal interface ExactActivity {
    val owner: Executor
    val sessionHandle: Long

    fun <T> getSystemService(type: Class<T>): T?

    fun nowMs(): Long

    fun drainOwner()
}

internal const val OPEN = 0
internal const val BYTES = 1
internal const val CLOSED = 2
internal const val IDLE = 3
internal const val FAILED = 4
internal const val MESSAGE = 5
internal const val SENT = 6
internal const val REFUSED = 7

internal data class Input(val kind: Int, val status: Int, val text: String)

/** Stands in for the engine and for the threads of the app. */
internal class Host(pkg: String) {
    private val timers = Executors.newScheduledThreadPool(1) { Thread(it).apply { isDaemon = true } }
    private val owner = Executors.newSingleThreadExecutor { Thread(it).apply { isDaemon = true } }
    private val waiting = ConcurrentHashMap<Runnable, ScheduledFuture<*>>()
    private val type = Class.forName("$pkg.EventStreams")
    private val inputs = LinkedBlockingQueue<Input>()

    /** Whether the engine takes each read at once. */
    @Volatile var reads = true

    /** Whether the timers of the owner run. Without them only the socket limits a wait. */
    var wakes = true
    var retryOnIdle: ByteArray? = null

    private val streams: Any = type.constructors.single().newInstance(
        owner,
        { task: Runnable, ms: Long -> if (wakes) waiting.put(task, timers.schedule(task, ms, TimeUnit.MILLISECONDS)); true },
        { task: Runnable -> waiting.remove(task)?.cancel(false); Unit },
        { address: String -> address },
        { id: Long, kind: Int, status: Int, data: ByteArray ->
            inputs.add(Input(kind, status, String(data)))
            if ((kind == BYTES || kind == MESSAGE) && reads) run(command(1, id))
            if (kind in CLOSED..FAILED || kind == REFUSED || kind == OPEN && status !in listOf(200, 101)) run(command(2, id))
            if (kind == IDLE) retryOnIdle?.let(::run)
        },
    )

    private fun run(commands: ByteArray) {
        type.getMethod("run", ByteArray::class.java).invoke(streams, commands)
    }

    private fun command(kind: Int, id: Long) = frame(kind, id).array()

    private fun frame(kind: Int, id: Long, more: Int = 0) =
        ByteBuffer.allocate(9 + more).order(ByteOrder.LITTLE_ENDIAN).put(kind.toByte()).putLong(id)

    fun open(server: ServerSocket, idle: Int, wait: Int, id: Long) =
        open("http://127.0.0.1:${server.localPort}/feed\u0000Accept\u0000text/event-stream\u0000X-Token\u0000a b", idle, wait, id)

    private fun open(request: String, idle: Int, wait: Int, id: Long): ByteArray {
        val frame = frame(0, id, 12 + request.length)
        frame.putInt(idle).putInt(wait).putInt(request.length).put(request.toByteArray())
        return frame.array()
    }

    fun start(server: ServerSocket, idle: Int, wait: Int = 0) {
        owner.submit { run(open(server, idle, wait, 1)) }.get()
    }

    fun start(url: String, idle: Int, vararg headers: String, wait: Int = 0) {
        val request = listOf(url, "X-Token", "a b", *headers).joinToString("\u0000")
        owner.submit { run(open(request, idle, wait, 1)) }.get()
    }

    fun send(text: String) {
        val body = text.toByteArray()
        owner.submit { run(frame(3, 1, 4 + body.size).putInt(body.size).put(body).array()) }.get()
    }

    fun take() = owner.submit { run(command(1, 1)) }.get()

    fun stop() = owner.submit { run(command(2, 1)) }.get()

    fun wake() = owner.submit { type.getMethod("wake").invoke(streams) }.get()

    fun remaining() = waiting.values.single().getDelay(TimeUnit.MILLISECONDS)

    fun next(within: Long = 3_000): Input? = inputs.poll(within, TimeUnit.MILLISECONDS)

    fun expect(kind: Int, status: Int = 0): String {
        val input = next()
        check(input?.kind == kind && input.status == status) { "got $input, not kind $kind with $status" }
        return input!!.text
    }

    fun silent() = next(300).let { check(it == null) { "got $it after the end" } }

    /** Checks the inputs once [reader], the thread of the only connection, can add no more. */
    fun silentAfter(reader: Thread) {
        reader.join(30_000)
        check(!reader.isAlive) { "the thread of the connection still runs" }
        owner.submit {}.get()
        next(0).let { check(it == null) { "got $it after the end" } }
    }
}

private fun readers() = Thread.getAllStackTraces().keys.filter { it.name == "ExactStream" }

/**
 * Waits until this thread is inside a read of its socket. A thread that hears of a stop outside a read
 * ends by itself and closes its socket, whether or not the stop closed it.
 */
private fun Thread.awaitRead() {
    val deadline = System.nanoTime() + 30_000_000_000
    while (stackTrace.none { it.className.startsWith("java.net.Socket") && it.methodName == "read" }) {
        if (!isAlive || System.nanoTime() > deadline) throw TimeoutException("$name reads no socket")
        Thread.sleep(50)
    }
}

internal fun Socket.head(): String {
    val head = StringBuilder()
    while (!head.endsWith("\r\n\r\n")) head.append(getInputStream().read().also { check(it >= 0) }.toChar())
    return head.toString()
}

internal fun Socket.say(text: String) = getOutputStream().write(text.toByteArray())

internal fun serving(use: (ServerSocket) -> Unit) =
    ServerSocket(0, 5, InetAddress.getByAddress(byteArrayOf(127, 0, 0, 1))).use {
        it.soTimeout = 3_000
        use(it)
    }

internal fun Socket.isLeft() {
    soTimeout = 3_000
    val end = runCatching { getInputStream().read() }
    check(end.getOrDefault(-1) < 0 && end.exceptionOrNull() !is java.net.SocketTimeoutException) { "the socket stayed open" }
}

/** Reads the servers of this process through [EventStreams]. The arguments name each seeded copy and its case. */
object EventStreamsTest {
    private const val HEAD = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nConnection: close\r\n\r\n"

    private val cases = mapOf<String, (Host) -> Unit>(
        "the server gets the headers of the request and no wish for gzip" to { host ->
            serving { server ->
                host.start(server, 60_000)
                server.accept().use {
                    val head = it.head()
                    for (line in listOf("GET /feed HTTP/1.1", "Accept: text/event-stream", "X-Token: a b", "Accept-Encoding: identity")) {
                        check("$line\r\n" in head) { "$line is missing: $head" }
                    }
                    it.say(HEAD + "data: 1\n\n")
                    check(host.expect(OPEN, 200) == "text/event-stream")
                    check(host.expect(BYTES) == "data: 1\n\n")
                }
                host.expect(CLOSED)
                host.silent()
            }
        },
        "a redirect ends the stream" to { host ->
            serving { server ->
                host.start(server, 60_000)
                server.accept().use {
                    it.head()
                    it.say("HTTP/1.1 302 Found\r\nLocation: /other\r\nContent-Length: 0\r\n\r\n")
                    host.expect(OPEN, 302)
                }
                host.silent()
            }
        },
        "the engine takes one small part at a time" to { host ->
            host.reads = false
            serving { server ->
                host.start(server, 60_000)
                server.accept().use {
                    it.head()
                    val sent = (0 until 1_000).joinToString(",")
                    it.say(HEAD + sent)
                    host.expect(OPEN, 200)
                    var got = ""
                    while (got.length < sent.length) {
                        val part = host.expect(BYTES)
                        check(part.length <= 1024) { "${part.length} bytes at once" }
                        got += part
                        host.next(50).let { check(it == null) { "a part came before the engine took the last" } }
                        host.take()
                    }
                    check(got == sent)
                }
            }
        },
        "a server that never ends its headers is silent" to { host ->
            serving { server ->
                host.start(server, 600)
                server.accept().use {
                    it.head()
                    it.say("HTTP/1.1 200 OK\r\nX-Slow: ")
                    val deadline = System.nanoTime() + 1_500_000_000
                    while (System.nanoTime() < deadline && runCatching { it.say("a") }.isSuccess) Thread.sleep(100)
                }
                host.expect(IDLE)
                host.silent()
            }
        },
        "each byte renews the time that a server may be silent" to { host ->
            serving { server ->
                host.start(server, 700)
                server.accept().use {
                    it.head()
                    it.say(HEAD)
                    host.expect(OPEN, 200)
                    repeat(4) { _ ->
                        Thread.sleep(300)
                        it.say(":")
                        check(host.expect(BYTES) == ":")
                    }
                    host.expect(IDLE)
                    it.isLeft()
                }
                host.silent()
            }
        },
        "a connection waits before it opens and can be stopped until then" to { host ->
            serving { server ->
                host.start(server, 60_000, 800)
                server.soTimeout = 400
                check(runCatching { server.accept() }.isFailure) { "it opened at once" }
                server.soTimeout = 3_000
                server.accept().use {
                    it.head()
                    it.say("HTTP/1.1 500 Failed\r\nContent-Length: 0\r\n\r\n")
                    host.expect(OPEN, 500)
                }
                host.start(server, 60_000, 400)
                host.stop()
                server.soTimeout = 800
                check(runCatching { server.accept() }.isFailure) { "it opened after its end" }
            }
        },
        "an app that slept opens a connection whose wait has passed" to { host ->
            serving { server ->
                host.start(server, 60_000, 30_000)
                SystemClock.slept += 30_000
                host.wake()
                server.accept().close()
            }
        },
        "a wake ends the current wait and leaves the next wait alone" to { host ->
            serving { server ->
                host.start(server, 60_000, 30_000)
                host.wake()
                server.accept().use {
                    it.head()
                    host.wake()
                    it.say(HEAD)
                    host.expect(OPEN, 200)
                }
                host.expect(CLOSED)
                host.start(server, 60_000, 30_000)
                check(host.remaining() in 1..30_000) { "the next wait must still apply" }
                host.stop()
            }
        },
        "a wake opens the retry of a stream that went silent in its sleep" to { host ->
            serving { server ->
                host.retryOnIdle = host.open(server, 60_000, 30_000, 2)
                host.start(server, 60_000)
                server.accept().use {
                    it.head()
                    it.say(HEAD)
                    host.expect(OPEN, 200)
                    SystemClock.slept += 60_000
                    host.wake()
                    host.expect(IDLE)
                    it.isLeft()
                }
                server.accept().use {
                    it.head()
                    it.say(HEAD)
                    host.expect(OPEN, 200)
                }
                host.expect(CLOSED)
            }
        },
        "an app that slept hears once that the stream was silent" to { host ->
            serving { server ->
                for (lost in listOf(true, false)) {
                    host.start(server, 60_000)
                    server.accept().use {
                        it.head()
                        it.say(HEAD)
                        host.expect(OPEN, 200)
                        SystemClock.slept += 60_000
                        if (lost) it.close() else host.wake()
                        host.expect(IDLE)
                        host.wake()
                        host.silent()
                    }
                }
            }
        },
        "a stopped stream closes its socket and says nothing more" to { host ->
            serving { server ->
                val others = readers().toSet()
                host.start(server, 60_000)
                val reader = (readers() - others).single()
                server.accept().use {
                    it.head()
                    it.say(HEAD)
                    host.expect(OPEN, 200)
                    reader.awaitRead()
                    host.stop()
                    // This end stays open, so only the client can have closed the connection.
                    it.isLeft()
                    host.silentAfter(reader)
                }
            }
        },
        "a refused connection has a reason" to { host ->
            val gone = ServerSocket(0).also { it.close() }
            host.start(gone, 60_000)
            check(host.expect(FAILED).isNotEmpty())
            host.silent()
        },
    )

    @JvmStatic
    fun main(args: Array<String>) {
        val cases = cases + socketCases
        for ((name, case) in cases) {
            runCatching { case(Host("exact.android.real")) }.onFailure { throw AssertionError(name, it) }
        }
        val seeds = args.toList().chunked(2)
        for ((pkg, name) in seeds) {
            val refusal = runCatching { cases.getValue(name)(Host("exact.android.$pkg")) }.exceptionOrNull()
            // A case that could not reach its check refuses nothing.
            if (refusal is TimeoutException) throw AssertionError("$pkg: $name", refusal)
            check(refusal != null) { "$pkg passed: $name" }
        }
        println("EventStreamsTest passed; refused ${seeds.size} seeds")
    }
}
