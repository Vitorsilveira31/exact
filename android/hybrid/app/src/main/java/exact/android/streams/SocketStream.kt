package exact.android

import android.security.NetworkSecurityPolicy
import java.io.BufferedInputStream
import java.io.DataInputStream
import java.io.EOFException
import java.io.IOException
import java.net.InetAddress
import java.net.InetSocketAddress
import java.net.Socket
import java.net.URI
import java.nio.ByteBuffer
import java.nio.charset.CharacterCodingException
import java.security.MessageDigest
import java.security.SecureRandom
import java.util.Base64
import java.util.concurrent.LinkedBlockingDeque
import javax.net.ssl.SSLSocket
import javax.net.ssl.SSLSocketFactory
import kotlin.concurrent.thread

/** The connection of a WebSocket source, or null for an HTTP one. */
internal fun webSocket(host: EventStreams, id: Long, request: List<String>, idle: Int, wait: Int): StreamConnection? =
    if (request[0].startsWith("ws", ignoreCase = true)) SocketStream(host, id, request, idle, wait) else null

/**
 * One connection of a WebSocket source (LLP 1016.000 D15, RFC 6455). One thread connects and reads.
 * Once the connection is open, a second one writes, so that a server which does not read never keeps
 * the owner waiting.
 */
internal class SocketStream(
    host: EventStreams,
    id: Long,
    private val request: List<String>,
    private val idle: Int,
    wait: Int,
) : StreamConnection(host, id, idle, wait) {
    private class Frame(val kind: Int, val body: ByteArray)

    /** How a connection ends: what the engine hears and the code that the server gets. */
    private class End(val kind: Int, val code: Int, why: String) : IOException(why)

    private val random = SecureRandom()
    private val frames = LinkedBlockingDeque<Frame>()

    @Volatile private var tcp = Socket()

    /** What the client reads and writes: [tcp], or TLS over it. Closing it closes both. */
    private var socket: Socket? = null

    @Volatile private var writer: Thread? = null

    /** The close frame is the last one. The first end of a connection chooses its code. */
    private var closing = false

    /** The ping that waits for its echo, which alone renews the time that a server may be silent. */
    private var ping: ByteArray? = null
    private var pings = 0L

    override fun send(text: ByteArray) {
        if (writer == null) return
        frames.put(Frame(TEXT, text))
    }

    override fun close() {
        // This ends a connect, a handshake and an upgrade.
        if (writer == null) {
            runCatching { tcp.close() }
            return
        }
        end(1000)
        // The writer closes the socket after that frame, unless the server does not take it.
        host.later({ runCatching { tcp.close() } }, GOODBYE)
    }

    /** Half of the idle time without a sign of life asks the server for one. */
    override fun next(left: Long): Long {
        if (ping != null) return left
        // A timer from before the opening must not fire later than the first ping is due.
        if (writer == null) return minOf(left, idle / 2L)
        if (left > idle / 2) return left - idle / 2
        val token = ByteBuffer.allocate(8).putLong(++pings).array()
        ping = token
        frames.put(Frame(PING, token))
        return left
    }

    override fun hear() {
        super.hear()
        ping = null
    }

    private fun end(code: Int): Unit = synchronized(frames) {
        if (closing) return
        closing = true
        frames.clear()
        frames.put(Frame(CLOSE, if (code == NO_CODE) ByteArray(0) else byteArrayOf((code shr 8).toByte(), code.toByte())))
    }

    override fun follow() {
        var end: End? = null
        try {
            follow(URI(host.address(request[0])))
        } catch (stop: End) {
            end = stop
        } catch (_: EOFException) {
            end = End(FAILED, 1000, "WebSocket closed: 1006")
        } catch (error: Exception) {
            end = End(FAILED, 1000, error.message ?: "$error")
        }
        end(end!!.code)
        report(end.kind, data = end.message!!.toByteArray())
        val writer = writer
        writer?.join(GOODBYE)
        // A TLS socket can wait for a blocked write before it closes.
        if (writer?.isAlive == true) runCatching { tcp.close() }
        runCatching { (socket ?: tcp).close() }
    }

    private fun follow(url: URI): Nothing {
        val secure = url.scheme.equals("wss", ignoreCase = true)
        val name = url.host?.trim('[', ']') ?: throw IOException("The address has no host")
        if (!secure && !NetworkSecurityPolicy.getInstance().isCleartextTrafficPermitted(name)) {
            throw IOException("Cleartext WebSocket traffic to $name is not permitted")
        }
        val port = if (url.port >= 0) url.port else if (secure) 443 else 80
        // The owner's deadline also ends all of this by closing the socket.
        connect(name, port)
        tcp.tcpNoDelay = true
        val socket = if (secure) layered(name, port) else tcp
        this.socket = socket
        socket.soTimeout = idle
        (socket as? SSLSocket)?.startHandshake()
        val input = DataInputStream(BufferedInputStream(socket.getInputStream()))
        upgrade(url, socket, input)
        // From here on, only the owner's timer limits a silence.
        socket.soTimeout = 0
        writer = thread(isDaemon = true, name = "ExactSocketSend") { write(socket) }
        // The owner can have stopped the connection before it had a writer.
        if (cancelled) throw EOFException()
        report(OPEN, 101)
        while (true) {
            report(MESSAGE, data = message(input))
            taken.acquire()
            if (cancelled) throw EOFException()
        }
    }

    /** Try each address of the host, and leave the later ones a share of the time. */
    private fun connect(name: String, port: Int) {
        val addresses = InetAddress.getAllByName(name)
        for ((at, address) in addresses.withIndex()) {
            // A socket that failed cannot connect again.
            if (at > 0) tcp = Socket()
            // A stop closes only the socket that it finds.
            if (cancelled) throw EOFException()
            try {
                // A limit of 0 would be none.
                return tcp.connect(InetSocketAddress(address, port), maxOf(1, idle / addresses.size))
            } catch (error: IOException) {
                tcp.close()
                if (at == addresses.lastIndex) throw error
            }
        }
    }

    /** The system decides which certificates it trusts, as for HTTPS. A plain socket checks no name by itself. */
    private fun layered(name: String, port: Int): Socket {
        val factory = SSLSocketFactory.getDefault() as SSLSocketFactory
        val socket = factory.createSocket(tcp, name, port, true) as SSLSocket
        socket.sslParameters = socket.sslParameters.apply { endpointIdentificationAlgorithm = "HTTPS" }
        return socket
    }

    /** Ask for a WebSocket and check the answer (sections 4.1 and 4.2.2). */
    private fun upgrade(url: URI, socket: Socket, input: DataInputStream) {
        val key = Base64.getEncoder().encodeToString(ByteArray(16).also(random::nextBytes))
        val path = url.rawPath.orEmpty().ifEmpty { "/" } + url.rawQuery?.let { "?$it" }.orEmpty()
        val ask = StringBuilder("GET $path HTTP/1.1\r\nHost: ${url.rawAuthority.substringAfterLast('@')}\r\n")
        ask.append("Upgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Key: $key\r\n")
        var protocol: String? = null
        for (at in 1 until request.size - 1 step 2) {
            val (field, value) = request.subList(at, at + 2)
            // A parameter can fill the value.
            if (value.any { it < ' ' && it != '\t' }) throw IOException("The header $field has a line break")
            if (field.equals(PROTOCOL, true)) protocol = value
            ask.append("$field: $value\r\n")
        }
        socket.getOutputStream().write(ask.append("\r\n").toString().toByteArray())
        val head = StringBuilder()
        while (!head.endsWith("\r\n\r\n")) {
            if (head.length > LONGEST_HEAD) throw IOException("The answer of the server is too long")
            head.append(input.readUnsignedByte().toChar())
        }
        val lines = head.trimEnd().split("\r\n")
        if (lines[0].split(' ').take(2) != listOf("HTTP/1.1", "101")) {
            throw IOException("The server answered `${lines[0]}` in place of a WebSocket")
        }
        val fields = lines.map { it.substringBefore(':') to it.substringAfter(':', "").trim() }
        fun answer(name: String) = fields.filter { it.first.equals(name, true) }.joinToString(",") { it.second }.ifEmpty { null }
        fun names(name: String, token: String) = answer(name).orEmpty().split(',').any { it.trim().equals(token, true) }
        val proof = MessageDigest.getInstance("SHA-1").digest((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").toByteArray())
        if (!names("Upgrade", "websocket") || !names("Connection", "upgrade") ||
            answer("Sec-WebSocket-Accept") != Base64.getEncoder().encodeToString(proof) ||
            answer("Sec-WebSocket-Extensions") != null
        ) throw IOException("The server's WebSocket handshake is not valid")
        // A browser also fails a connection whose server does not take the subprotocol.
        if (answer(PROTOCOL) != protocol) throw IOException("The server did not accept the WebSocket subprotocol")
    }

    /** The next text message. Its fragments can have control frames between them (section 5.4). */
    private fun message(input: DataInputStream): ByteArray {
        var text: ByteArray? = null
        while (true) {
            val head = input.readUnsignedByte()
            val size = input.readUnsignedByte()
            val kind = head and 0x0f
            val last = head and 0x80 != 0
            if (head and 0x70 != 0 || kind !in 0..2 && kind !in CLOSE..PONG) broken("an unknown frame")
            if (size and 0x80 != 0) broken("a masked frame")
            if (kind >= CLOSE && (!last || size > 125)) broken("a control frame in parts")
            val length = when (size) {
                126 -> input.readUnsignedShort().toLong()
                127 -> input.readLong()
                else -> size.toLong()
            }
            // A control frame is no part of the message.
            val held = if (kind < CLOSE) text?.size ?: 0 else 0
            if (length !in 0..(LONGEST - held)) throw End(REFUSED, 1009, "Event exceeds 64 KiB")
            val body = ByteArray(length.toInt()).also(input::readFully)
            when (kind) {
                CLOSE -> throw closed(body)
                // The latest pong also answers the earlier pings.
                PING -> synchronized(frames) {
                    if (!closing) {
                        frames.removeIf { it.kind == PONG }
                        frames.putFirst(Frame(PONG, body))
                    }
                }
                PONG -> host.owner.execute { if (host.holds(this) && ping.contentEquals(body)) hear() }
                BINARY -> if (text == null) throw End(REFUSED, 1003, "Binary WebSocket message") else broken("a frame out of order")
                TEXT -> if (text == null) text = body else broken("a frame out of order")
                else -> text = text?.plus(body) ?: broken("a frame out of order")
            }
            if (last && kind < CLOSE) return checked(text!!, "The WebSocket text is not UTF-8")
        }
    }

    private fun broken(why: String): Nothing = throw End(FAILED, 1002, "WebSocket protocol error: $why")

    private fun checked(text: ByteArray, why: String) = try {
        Charsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(text))
        text
    } catch (_: CharacterCodingException) {
        throw End(FAILED, 1007, why)
    }

    private fun closed(body: ByteArray): End {
        val code = when (body.size) {
            0 -> NO_CODE
            1 -> 0
            else -> ByteBuffer.wrap(body).short.toInt() and 0xffff
        }
        if (body.size > 2) checked(body.copyOfRange(2, body.size), "The WebSocket close reason is not UTF-8")
        return when (code) {
            1000 -> End(CLOSED, code, "")
            in 1001..1003, NO_CODE, in 1007..1014, in 3000..4999 -> End(FAILED, code, "WebSocket closed: $code")
            else -> broken("a close frame without a valid code")
        }
    }

    private fun write(socket: Socket) {
        val output = socket.getOutputStream()
        var kind = PING
        // A part of a frame can have left when a write fails, so nothing can follow it.
        var whole = true
        while (kind != CLOSE) {
            val frame = frames.take()
            kind = frame.kind
            whole = whole && runCatching { output.write(masked(frame)) }.isSuccess
            // The reader hears how a broken connection ends, after the messages before it.
            if (kind == TEXT) report(SENT, if (whole) 1 else 0)
        }
        runCatching { socket.close() }
    }

    /** A whole message in one frame, under a mask of its own (section 5.3). */
    private fun masked(frame: Frame): ByteArray {
        val mask = ByteArray(4).also(random::nextBytes)
        val size = frame.body.size
        val bytes = ByteBuffer.allocate(size + 14).put((0x80 or frame.kind).toByte())
        when {
            size < 126 -> bytes.put((0x80 or size).toByte())
            size <= 0xffff -> bytes.put((0x80 or 126).toByte()).putShort(size.toShort())
            else -> bytes.put((0x80 or 127).toByte()).putLong(size.toLong())
        }
        bytes.put(mask)
        for (at in 0 until size) bytes.put((frame.body[at].toInt() xor mask[at and 3].toInt()).toByte())
        return bytes.array().copyOf(bytes.position())
    }

    private companion object {
        const val TEXT = 1
        const val BINARY = 2
        const val CLOSE = 8
        const val PING = 9
        const val PONG = 10

        /** A close frame without a code reads as this one, which no frame can carry (section 7.1.5). */
        const val NO_CODE = 1005
        const val PROTOCOL = "Sec-WebSocket-Protocol"

        /** The longest message, in bytes of UTF-8. */
        const val LONGEST = 65_536
        const val LONGEST_HEAD = 16_384

        /** How long a connection that ends waits for its close frame to leave, in milliseconds. */
        const val GOODBYE = 1_000L
    }
}
