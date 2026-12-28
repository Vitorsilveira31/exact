package exact.android

import android.content.res.AssetManager
import android.net.ConnectivityManager
import android.net.Network
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import java.io.IOException
import java.net.HttpURLConnection
import java.net.SocketTimeoutException
import java.net.URL
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.Executor
import java.util.concurrent.Semaphore
import kotlin.concurrent.thread

internal const val EVENT_STREAMS = true
internal typealias StreamSlot = EventStreams

internal object StreamNative {
    /** Gives the shared app its rows of `event_streams`, before a window asks for the first stream. */
    @JvmStatic external fun declare(app: Long, rows: ByteArray)

    /** The commands of `Session::take_streams`, or null when there are none. */
    @JvmStatic external fun take(handle: Long, nowMs: Long): ByteArray?

    @JvmStatic external fun input(handle: Long, id: Long, kind: Int, status: Int, data: ByteArray, nowMs: Long)
}

internal fun eventStreams(host: ExactActivity, address: (String) -> String): EventStreams {
    val timers = Handler(Looper.getMainLooper())
    val streams = EventStreams(host.owner, timers::postDelayed, timers::removeCallbacks, address) { id, kind, status, data ->
        val session = host.sessionHandle
        if (session != 0L) {
            StreamNative.input(session, id, kind, status, data, host.nowMs())
            host.drainOwner()
        }
    }
    host.getSystemService(ConnectivityManager::class.java)?.let(streams::watch)
    return streams
}

internal fun declareStreams(app: Long, assets: AssetManager) {
    check(app != 0L) { "event_streams requires a shared Android app session" }
    StreamNative.declare(app, assets.open("event-streams").use { it.readBytes() })
}

internal fun EventStreams.drain(handle: Long, nowMs: Long) {
    StreamNative.take(handle, nowMs)?.let(::run)
}

/**
 * Carries the connections of a session's declared streams (LLP 1016.000 D12). The engine decides when
 * each one opens and ends. Every function runs on the owner thread.
 */
internal class EventStreams(
    val owner: Executor,
    val later: (Runnable, Long) -> Boolean,
    val forget: (Runnable) -> Unit,
    val address: (String) -> String,
    /** Gives the engine one input of a connection and runs the commands that it answers with. */
    val input: (id: Long, kind: Int, status: Int, data: ByteArray) -> Unit,
) {
    private val open = HashMap<Long, StreamConnection>()
    private var stopWatching: (() -> Unit)? = null

    fun watch(manager: ConnectivityManager) {
        val callback = object : ConnectivityManager.NetworkCallback() {
            // Registration itself reports the current network.
            private var current = manager.activeNetwork

            override fun onAvailable(network: Network) {
                if (current != network) owner.execute(::wake)
                current = network
            }

            override fun onLost(network: Network) {
                if (current == network) current = null
            }
        }
        manager.registerDefaultNetworkCallback(callback)
        stopWatching = { manager.unregisterNetworkCallback(callback) }
    }

    fun run(commands: ByteArray) {
        val data = ByteBuffer.wrap(commands).order(ByteOrder.LITTLE_ENDIAN)
        while (data.hasRemaining()) {
            val kind = data.get().toInt()
            val id = data.long
            when (kind) {
                0 -> {
                    val idle = data.int
                    val wait = data.int
                    val request = String(ByteArray(data.int).also(data::get)).split('\u0000')
                    val stream = webSocket(this, id, request, idle, wait) ?: EventStream(this, id, request, idle, wait)
                    open[id] = stream
                    stream.check()
                }
                1 -> open[id]?.read()
                3 -> {
                    val text = ByteArray(data.int).also(data::get)
                    open[id]?.send(text)
                }
                else -> open.remove(id)?.cancel()
            }
        }
    }

    fun holds(stream: StreamConnection) = open[stream.id] === stream

    fun wake() {
        // Checking an expired connection can replace it with a retry in the same turn.
        open.values.toList().forEach(StreamConnection::check)
        open.values.forEach(StreamConnection::retryNow)
    }

    fun close() {
        stopWatching?.invoke()
        stopWatching = null
        open.values.forEach(StreamConnection::cancel)
        open.clear()
    }
}

/** One connection. A thread of its own waits for the server, one read at a time. */
internal abstract class StreamConnection(
    protected val host: EventStreams,
    val id: Long,
    private val idle: Int,
    wait: Int,
) {
    private val timer = Runnable { host.owner.execute(::check) }

    /** When the connection opens, and then when its silence has lasted too long. */
    private var due = SystemClock.elapsedRealtime() + wait
    private var started = false

    /** The engine has taken the last read. */
    protected val taken = Semaphore(0)

    @Volatile protected var cancelled = false

    /** Runs on the thread of the connection until it ends. */
    protected abstract fun follow()

    /** Closes the socket, which also ends [follow]. */
    protected abstract fun close()

    open fun send(text: ByteArray) = Unit

    /** How long the timer waits when the silence can last [left] milliseconds more. */
    protected open fun next(left: Long) = left

    fun retryNow() {
        if (started) return
        due = SystemClock.elapsedRealtime()
        check()
    }

    fun check() {
        if (!host.holds(this)) return
        host.forget(timer)
        if (due <= SystemClock.elapsedRealtime()) {
            if (started) return host.input(id, IDLE, 0, ByteArray(0))
            started = true
            hear()
            thread(isDaemon = true, name = "ExactStream", block = ::follow)
        }
        val left = due - SystemClock.elapsedRealtime()
        host.later(timer, if (started) next(left) else left)
    }

    fun read() {
        hear()
        taken.release()
    }

    fun cancel() {
        cancelled = true
        host.forget(timer)
        close()
        taken.release()
    }

    protected open fun hear() {
        due = SystemClock.elapsedRealtime() + idle
    }

    protected fun report(kind: Int, status: Int = 0, data: ByteArray = ByteArray(0)) = host.owner.execute {
        if (!host.holds(this)) return@execute
        // The system closes the sockets of a sleeping app, which can be why no byte came.
        val silent = kind in CLOSED..FAILED && due <= SystemClock.elapsedRealtime()
        if (kind == OPEN) hear()
        host.input(id, if (silent) IDLE else kind, status, data)
    }

    /** The kinds of `StreamInput` in its order. */
    protected companion object {
        const val OPEN = 0
        const val BYTES = 1
        const val CLOSED = 2
        const val IDLE = 3
        const val FAILED = 4
        const val MESSAGE = 5
        const val SENT = 6
        const val REFUSED = 7
    }
}

/** The connection of an HTTP source. */
internal class EventStream(
    host: EventStreams,
    id: Long,
    private val request: List<String>,
    private val idle: Int,
    wait: Int,
) : StreamConnection(host, id, idle, wait) {
    @Volatile private var connection: HttpURLConnection? = null

    override fun close() {
        connection?.disconnect()
    }

    override fun follow() {
        try {
            val connection = URL(host.address(request[0])).openConnection() as? HttpURLConnection
                ?: throw IOException("The address is not an HTTP URL")
            this.connection = connection
            connection.instanceFollowRedirects = false
            connection.useCaches = false
            // They also end a thread whose connection was cancelled before it had a socket.
            connection.connectTimeout = idle
            connection.readTimeout = idle
            // The platform would ask for gzip, and a server that compresses holds events back.
            connection.setRequestProperty("Accept-Encoding", "identity")
            for (at in 1 until request.size - 1 step 2) connection.addRequestProperty(request[at], request[at + 1])
            if (cancelled) return
            val status = connection.responseCode
            report(OPEN, status, connection.contentType.orEmpty().toByteArray())
            // The engine ends every other answer.
            if (status != 200) return
            val piece = ByteArray(PIECE)
            while (!cancelled) {
                val count = connection.inputStream.read(piece)
                if (count < 0) return report(CLOSED)
                report(BYTES, data = piece.copyOf(count))
                taken.acquire()
            }
        } catch (_: SocketTimeoutException) {
            report(IDLE)
        } catch (error: Exception) {
            report(FAILED, data = (error.message ?: "$error").toByteArray())
        } finally {
            connection?.disconnect()
        }
    }

    private companion object {
        /** A burst reaches the engine in small parts, so that a touch can run between them. */
        const val PIECE = 1024
    }
}
