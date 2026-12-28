package exact.android

import android.content.Context
import java.io.Closeable
import java.io.DataInputStream
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.net.HttpURLConnection
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.Proxy
import java.net.ServerSocket
import java.net.Socket
import java.net.SocketException
import java.net.SocketTimeoutException
import java.net.URL
import java.nio.ByteBuffer
import java.util.UUID
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

internal const val APP_HTTP = true

internal object AppHttpNative {
    @JvmStatic external fun install(handle: Long, client: AppHttpClient, waker: AuthFenceWaker)

    /** Whether the session took an answer or a request to a module. */
    @JvmStatic external fun wake(handle: Long, nowMs: Long): Boolean
}

internal fun installAppHttp(handle: Long, context: Context, waker: AuthFenceWaker) {
    var client = if (APP_UPLOAD) appUploadClient(context) else AppHttpClient()
    if (APP_DOWNLOAD) client = appDownloadClient(context, client)
    AppHttpNative.install(handle, client, waker)
}

internal fun wakeAppHttp(handle: Long, nowMs: Long): Boolean = AppHttpNative.wake(handle, nowMs)

/** Sends the requests of `exact:http` for one session. */
internal open class AppHttpClient {
    private val requests = ConcurrentHashMap<Long, AppHttpRequest>()

    /**
     * The steps of `app_http::Step`. Only the first can run before `Close`, which any thread calls.
     * [data] is memory of the caller that ends with the call.
     */
    open fun step(step: Int, id: Long, data: ByteBuffer): ByteArray? {
        when (step) {
            0 -> requests[id] = AppHttpRequest(data)
            1 -> return requests[id]?.write(data)
            2 -> return requests[id]?.head()
            3 -> return requests[id]?.read()
            else -> requests.remove(id)?.close()
        }
        return null
    }
}

/**
 * One request on one connection.
 *
 * The app's grants allowed an address, and `HttpURLConnection` looks the name up again and repeats
 * some requests after a lost connection. It therefore connects through a SOCKS proxy (RFC 1928) of
 * this request, which takes one connection and opens it to that address. TLS still sees the name.
 *
 * Android refuses plain HTTP to every name but [PLAIN_HTTP] (LLP 1133.036 D5), so such a request
 * goes there with the name of its server in `Host`. A name of its own for each request keeps it
 * apart from the cookies that a [java.net.CookieHandler] of the app may hold.
 */
private class AppHttpRequest(frame: ByteBuffer) : Closeable {
    private val length = frame.long
    private val address = InetAddress.getByAddress(ByteArray(frame.get().toInt()).also(frame::get))
    private val request = HttpTransport.decodeRequestsFrame(ByteArray(frame.remaining()).also(frame::get)).single()
    private val url = URL(request.url)
    private val sockets = ArrayList<Closeable>()
    private var closed = false
    private var connection: HttpURLConnection? = null
    private var body: InputStream? = null

    /** Every part of the body and of the response passes through these bytes. */
    private val part = ByteArray(PART)

    @Volatile private var refusal: String? = null

    /** When a byte last went to the server or came from it. */
    @Volatile private var moved = 0L

    override fun close() = synchronized(sockets) {
        closed = true
        sockets.forEach { runCatching(it::close) }
    }

    private fun <T : Closeable> own(socket: T): T = synchronized(sockets) {
        sockets.add(socket)
        if (closed) {
            socket.close()
            throw IOException("HTTP call cancelled")
        }
        socket
    }

    /** Sends the next part of the body. No answer means that the request failed, and [head] says why. */
    fun write(data: ByteBuffer): ByteArray? = try {
        val size = data.remaining()
        data.get(part, 0, size)
        connect().outputStream.write(part, 0, size)
        ByteArray(0)
    } catch (_: IOException) {
        null
    }

    private fun connect(): HttpURLConnection = connection ?: run {
        // HttpURLConnection would send it as POST.
        if (request.method == "GET" && length > 0) throw IOException("GET cannot have a body")
        val server = own(ServerSocket(0, 1, InetAddress.getByAddress(byteArrayOf(127, 0, 0, 1))))
        server.soTimeout = TIMEOUT_MS
        thread(name = "exact-http-relay") { relay(server) }
        val plain = url.protocol == "http"
        val target = if (plain) URL("http", "${UUID.randomUUID()}.$PLAIN_HTTP", url.port, url.file) else url
        val connection = target.openConnection(Proxy(Proxy.Type.SOCKS, server.localSocketAddress)) as HttpURLConnection
        connection.requestMethod = request.method
        connection.instanceFollowRedirects = false
        connection.useCaches = false
        for ((name, value) in request.headers) connection.addRequestProperty(name, value)
        if (plain) connection.setRequestProperty("Host", if (url.port < 0) url.host else "${url.host}:${url.port}")
        // The platform would keep the connection for a later request.
        connection.setRequestProperty("Connection", "close")
        if (length > 0 || request.method in setOf("POST", "PUT", "PATCH")) {
            connection.doOutput = true
            connection.setFixedLengthStreamingMode(length)
        }
        this.connection = connection
        connection
    }

    fun head(): ByteArray = try {
        val connection = connect()
        val status = connection.responseCode
        body = connection.errorStream ?: if (status < 400) connection.inputStream else null
        val headers = connection.headerFields.flatMap { (name, values) ->
            // The platform adds its own fields and gives the status line no name.
            if (name == null || name.startsWith("X-Android-")) emptyList() else values.map { name to it }
        }
        // The frame has room for 256 with the status.
        if (headers.size > 255) throw IOException("the response has ${headers.size} headers, more than 255")
        HttpTransport.encodeHeadersFrame(listOf(":status" to "$status") + headers)
    } catch (error: IOException) {
        // The system reports a refused second connection instead of the first one's end.
        val message = refusal ?: if (error is SocketException) "the connection was lost" else error.message
        HttpTransport.encodeHeadersFrame(listOf(":error" to (message ?: "$error")))
    }

    /** The next part of the body, or no bytes at its end. */
    fun read(): ByteArray = part.copyOf(maxOf(0, body?.read(part) ?: 0))

    private fun relay(server: ServerSocket) {
        try {
            val client = own(server.accept())
            server.close()
            val input = DataInputStream(client.getInputStream())
            val output = client.getOutputStream()
            fun skip(count: Int) = input.readFully(ByteArray(count))
            // The greeting names its methods. The request names a destination, which stays unread.
            skip(1)
            skip(input.readUnsignedByte())
            output.write(byteArrayOf(5, 0))
            skip(3)
            val name = when (input.readUnsignedByte()) {
                1 -> 4
                4 -> 16
                else -> input.readUnsignedByte()
            }
            skip(name + 2)
            val upstream = own(Socket(Proxy.NO_PROXY))
            upstream.connect(InetSocketAddress(address, if (url.port < 0) url.defaultPort else url.port), TIMEOUT_MS)
            moved = System.nanoTime()
            output.write(byteArrayOf(5, 0, 0, 1, 0, 0, 0, 0, 0, 0))
            thread(name = "exact-http-relay") { send(input, upstream) }
            receive(upstream, output)
            upstream.close()
            client.shutdownOutput()
        } catch (error: IOException) {
            refusal = error.message
            close()
        }
    }

    /**
     * Passes the request on until the client closes. A server can answer and close before it has read
     * the whole body. The client reads that answer only after it has written the rest, which ends here.
     */
    private fun send(from: InputStream, upstream: Socket) {
        val part = ByteArray(PART)
        var open = true
        while (true) {
            val count = runCatching { from.read(part) }.getOrDefault(-1)
            if (count < 0) break
            if (open) open = runCatching { upstream.getOutputStream().write(part, 0, count) }.isSuccess
            if (open) moved = System.nanoTime()
        }
        runCatching(upstream::close)
    }

    /** Passes the response on until the server closes, or until no byte has moved either way for a while. */
    private fun receive(upstream: Socket, to: OutputStream) {
        val part = ByteArray(PART)
        while (true) {
            val still = TimeUnit.NANOSECONDS.toMillis(System.nanoTime() - moved).toInt()
            if (still >= STILL_MS) throw SocketTimeoutException("The request timed out.")
            upstream.soTimeout = STILL_MS - still
            val count = try {
                upstream.getInputStream().read(part)
            } catch (_: SocketTimeoutException) {
                continue
            } catch (error: IOException) {
                // A server that answers and closes with bytes unread also resets the connection.
                if ("reset" in error.message.orEmpty()) break
                throw IOException("the connection was lost")
            }
            if (count < 0) break
            moved = System.nanoTime()
            to.write(part, 0, count)
        }
    }

    private companion object {
        const val TIMEOUT_MS = 30_000
        const val STILL_MS = 60_000
        const val PART = 64 * 1024

        /** The name that `exact-android-tool` writes into the network security configuration. */
        const val PLAIN_HTTP = "plain-http.exact.invalid"
    }
}
