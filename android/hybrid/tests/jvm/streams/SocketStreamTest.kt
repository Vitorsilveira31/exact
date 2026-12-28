package exact.android

import java.io.DataInputStream
import java.io.FilterOutputStream
import java.io.IOException
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.net.SocketAddress
import java.nio.ByteBuffer
import java.security.MessageDigest
import java.util.Base64
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import javax.net.ssl.SSLContext

private const val TEXT = 0x81
private const val BINARY = 0x82
private const val CLOSE = 0x88
private const val PING = 0x89
private const val PONG = 0x8a

/** Gives `pair.test` two addresses, of which only the second has a server. */
internal object Dial {
    @Volatile var before = {}
    @Volatile var dialed = false
    @Volatile var limit = -1

    /** The next write to the second address ends after half of its bytes. */
    @Volatile var breaks = false
    @Volatile var closed = CountDownLatch(1)

    fun addresses(name: String): Array<InetAddress> =
        if (name == "pair.test") arrayOf("::1", "127.0.0.1").map(InetAddress::getByName).toTypedArray() else InetAddress.getAllByName(name)

    /** The socket for the second address. */
    fun again(): Socket {
        dialed = false
        closed = CountDownLatch(1)
        before()
        return object : Socket() {
            override fun connect(endpoint: SocketAddress?, timeout: Int) {
                dialed = true
                limit = timeout
                super.connect(endpoint, timeout)
            }

            override fun getOutputStream() = object : FilterOutputStream(super.getOutputStream()) {
                override fun write(bytes: ByteArray) {
                    if (!breaks) return out.write(bytes)
                    breaks = false
                    out.write(bytes, 0, bytes.size / 2)
                    throw IOException("The write broke")
                }
            }

            override fun close() {
                super.close()
                closed.countDown()
            }
        }
    }
}

/** The server's end of a WebSocket. */
private class Peer(val socket: Socket, accept: String? = null, more: String = "", status: String = "101 Switching Protocols") {
    private val input = DataInputStream(socket.getInputStream())
    val head = socket.head()

    init {
        val key = head.lines().first { it.startsWith("Sec-WebSocket-Key: ") }.substringAfter(": ").trim()
        check(Base64.getDecoder().decode(key).size == 16)
        val digest = MessageDigest.getInstance("SHA-1").digest("${key}258EAFA5-E914-47DA-95CA-C5AB0DC85B11".toByteArray())
        val proof = accept ?: Base64.getEncoder().encodeToString(digest)
        socket.say("HTTP/1.1 $status\r\nUpgrade: WebSocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: $proof\r\n$more\r\n")
    }

    fun put(kind: Int, body: ByteArray) {
        val size = ByteBuffer.allocate(10).put(kind.toByte())
        if (body.size < 126) size.put(body.size.toByte()) else size.put(127).putLong(body.size.toLong())
        socket.getOutputStream().write(size.array().copyOf(size.position()) + body)
    }

    fun put(kind: Int, body: String) = put(kind, body.toByteArray())

    fun take(kind: Int): ByteArray {
        val got = input.readUnsignedByte()
        check(got == kind) { "got frame ${got.toString(16)}, not ${kind.toString(16)}" }
        val size = input.readUnsignedByte()
        check(size and 0x80 != 0) { "a client must mask its frames" }
        val length = when (size and 0x7f) {
            126 -> input.readUnsignedShort()
            127 -> input.readLong().toInt()
            else -> size and 0x7f
        }
        val mask = ByteArray(4).also(input::readFully)
        val body = ByteArray(length).also(input::readFully)
        return ByteArray(length) { (body[it].toInt() xor mask[it and 3].toInt()).toByte() }
    }

    fun closes(code: Int) = take(CLOSE).let { check(ByteBuffer.wrap(it).short.toInt() == code) { "closed with ${it.toList()}" } }
}

/** A TLS client says that it ends. Without that, the read fails as a cut connection. */
private fun Socket.saysEnd() = getInputStream().read().let { check(it == -1) { "got $it, not the end" } }

private fun writers() = Thread.getAllStackTraces().keys.filter { it.name == "ExactSocketSend" }

private fun ServerSocket.address(host: String = "127.0.0.1", scheme: String = "ws") = "$scheme://$host:$localPort/room?of=1"

private fun ServerSocket.peer(host: Host, idle: Int = 60_000, use: (Peer) -> Unit) {
    host.start(address(), idle)
    accept().use {
        it.soTimeout = 3_000
        val peer = Peer(it)
        host.expect(OPEN, 101)
        use(peer)
    }
}

/** Serves TLS with the certificate that the test's trust store holds, which names only `localhost`. */
private fun secure(use: (ServerSocket) -> Unit) = SSLContext.getDefault().serverSocketFactory.createServerSocket(0).use {
    it.soTimeout = 3_000
    use(it)
}

internal val socketCases = mapOf<String, (Host) -> Unit>(
    "a socket echoes text, answers a ping and hears the end" to { host ->
        serving { server ->
            server.peer(host) { peer ->
                for (line in listOf("GET /room?of=1 HTTP/1.1", "Host: 127.0.0.1:${server.localPort}", "X-Token: a b", "Sec-WebSocket-Version: 13")) {
                    check("$line\r\n" in peer.head) { "$line is missing: ${peer.head}" }
                }
                for (text in listOf("héllo", "x".repeat(300), "y".repeat(65_536))) {
                    host.send(text)
                    host.expect(SENT, 1)
                    val got = peer.take(TEXT)
                    check(String(got) == text)
                    peer.put(TEXT, got)
                    check(host.expect(MESSAGE) == text)
                }
                peer.put(0x01, "in ")
                peer.put(PING, "beat")
                peer.put(0x80, "parts")
                check(String(peer.take(PONG)) == "beat")
                check(host.expect(MESSAGE) == "in parts")
                peer.put(CLOSE, byteArrayOf(3, 0xe8.toByte()))
                host.expect(CLOSED)
                peer.closes(1000)
                peer.socket.isLeft()
            }
            host.silent()
        }
    },
    "a lost socket fails with its code" to { host ->
        serving { server ->
            server.peer(host) { it.put(CLOSE, byteArrayOf(0x0f, 0xa1.toByte())) }
            check(host.expect(FAILED) == "WebSocket closed: 4001")
            server.peer(host) {}
            check(host.expect(FAILED) == "WebSocket closed: 1006")
            host.silent()
        }
    },
    "a stopped socket closes with 1000 and says nothing more" to { host ->
        serving { server ->
            server.peer(host) { peer ->
                host.stop()
                peer.closes(1000)
                runCatching { peer.put(TEXT, "late") }
                peer.socket.isLeft()
                host.silent()
            }
        }
    },
    "the engine takes one message at a time" to { host ->
        host.reads = false
        serving { server ->
            server.peer(host) { peer ->
                peer.put(TEXT, "a")
                peer.put(TEXT, "b")
                check(host.expect(MESSAGE) == "a")
                host.next(200).let { check(it == null) { "$it came before the engine took the last" } }
                host.take()
                check(host.expect(MESSAGE) == "b")
            }
        }
    },
    "only the echo of a ping keeps a quiet socket open" to { host ->
        serving { server ->
            server.peer(host, 800) { peer ->
                repeat(3) { peer.put(PONG, peer.take(PING)) }
                host.next(1).let { check(it == null) { "got $it from a server that answers" } }
                peer.take(PING)
                peer.put(PONG, "another")
                host.expect(IDLE)
                peer.closes(1000)
            }
            host.silent()
        }
    },
    "a server that proves nothing or takes no subprotocol is no WebSocket" to { host ->
        serving { server ->
            host.start(server.address(), 60_000)
            server.accept().use { Peer(it, accept = "AAAA"); check("handshake" in host.expect(FAILED)) }
            for ((answer, takes) in listOf("" to false, "Sec-WebSocket-Protocol: chat\r\n" to true)) {
                host.start(server.address(), 60_000, "Sec-WebSocket-Protocol", "chat")
                server.accept().use {
                    Peer(it, more = answer)
                    if (takes) host.expect(OPEN, 101) else check("subprotocol" in host.expect(FAILED))
                }
            }
            host.expect(FAILED)
            for ((status, takes) in listOf("1010 Other" to false, "101" to true)) {
                host.start(server.address(), 60_000)
                server.accept().use {
                    Peer(it, status = status)
                    if (takes) host.expect(OPEN, 101) else check("1010" in host.expect(FAILED))
                }
            }
            host.expect(FAILED)
            host.start(server.address(), 60_000)
            server.accept().use {
                it.head()
                it.say("HTTP/1.1 302 Found\r\nLocation: /other\r\n\r\n")
                check("302" in host.expect(FAILED))
            }
        }
    },
    "a message that no other connection can repair is refused" to { host ->
        serving { server ->
            server.peer(host) { peer ->
                peer.put(BINARY, "b")
                check(host.expect(REFUSED) == "Binary WebSocket message")
                peer.closes(1003)
            }
            server.peer(host) { peer ->
                peer.put(TEXT, ByteArray(65_537))
                check(host.expect(REFUSED) == "Event exceeds 64 KiB")
                peer.closes(1009)
            }
        }
    },
    "a socket tries each address of its host until it is stopped" to { host ->
        serving { server ->
            host.start(server.address("pair.test"), 60_000)
            server.accept().use {
                Peer(it)
                host.expect(OPEN, 101)
            }
            host.expect(FAILED)
        }
        val gone = ServerSocket(0).use { it.address("pair.test") }
        val stopped = CountDownLatch(1)
        Dial.before = { host.stop(); stopped.countDown() }
        try {
            host.start(gone, 60_000)
            check(stopped.await(3, TimeUnit.SECONDS) && Dial.closed.await(3, TimeUnit.SECONDS))
        } finally {
            Dial.before = {}
        }
        check(!Dial.dialed) { "it dialed after its end" }
        host.silent()
    },
    "each address of a host has a limit of its own" to { host ->
        host.wakes = false
        Dial.limit = -1
        serving { server ->
            host.start(server.address("pair.test"), 1)
            host.next()
            check(Dial.limit > 0) { "the limit was ${Dial.limit} ms" }
        }
    },
    "a server that stalls before the opening ends the wait, and a quiet one after it does not" to { host ->
        host.wakes = false
        for (scheme in listOf("ws", "wss")) {
            ServerSocket(0).use { server ->
                server.soTimeout = 3_000
                host.start(server.address("localhost", scheme), 300)
                server.accept().use { host.expect(IDLE) }
            }
        }
        secure { server ->
            host.start(server.address("localhost", "wss"), 300)
            server.accept().use {
                it.head()
                host.expect(IDLE)
            }
            host.start(server.address("localhost", "wss"), 300)
            server.accept().use {
                val peer = Peer(it)
                host.expect(OPEN, 101)
                host.next(900).let { input -> check(input == null) { "got $input from an open socket" } }
                peer.put(TEXT, "still here")
                check(host.expect(MESSAGE) == "still here")
                host.stop()
            }
        }
    },
    "nothing follows a frame that left in part" to { host ->
        serving { server ->
            host.start(server.address("pair.test"), 60_000)
            server.accept().use {
                it.soTimeout = 3_000
                val peer = Peer(it)
                host.expect(OPEN, 101)
                host.send("whole")
                host.expect(SENT, 1)
                check(String(peer.take(TEXT)) == "whole")
                Dial.breaks = true
                for (text in listOf("broken", "next", "last")) host.send(text)
                repeat(3) { host.expect(SENT, 0) }
                peer.put(TEXT, "heard")
                check(host.expect(MESSAGE) == "heard")
                host.stop()
                // A frame of six bytes has six more before them.
                val rest = it.getInputStream().readBytes()
                check(rest.size == 6) { "${rest.size} bytes came after the last whole frame" }
            }
        }
    },
    "a stopped TLS socket sends its close frame and then ends TLS" to { host ->
        secure { server ->
            for (busy in listOf(false, true)) {
                host.start(server.address("localhost", "wss"), 60_000)
                server.accept().use {
                    it.soTimeout = 3_000
                    val peer = Peer(it)
                    host.expect(OPEN, 101)
                    if (busy) {
                        host.send("first")
                        host.expect(SENT, 1)
                        check(String(peer.take(TEXT)) == "first")
                    }
                    host.stop()
                    peer.closes(1000)
                    it.saysEnd()
                }
                host.start(server.address("localhost", "wss"), 60_000)
                server.accept().use {
                    it.soTimeout = 3_000
                    val peer = Peer(it)
                    host.expect(OPEN, 101)
                    peer.put(CLOSE, byteArrayOf(3, 0xe8.toByte()))
                    host.expect(CLOSED)
                    peer.closes(1000)
                    it.saysEnd()
                }
            }
        }
        host.silent()
    },
    "a stop ends a write that the server does not take" to { host ->
        fun stall(server: ServerSocket, address: String) {
            val others = writers().toSet()
            host.start(address, 60_000)
            server.accept().use {
                Peer(it)
                host.expect(OPEN, 101)
                val writer = (writers() - others).single()
                repeat(400) { host.send("x".repeat(65_536)) }
                while (host.next(500) != null) Unit
                host.stop()
                writer.join(3_000)
                check(!writer.isAlive) { "the write still waits" }
            }
        }
        serving { stall(it, it.address()) }
        secure { stall(it, it.address("localhost", "wss")) }
        host.silent()
    },
    "a socket that waits to open sets no timer for a ping" to { host ->
        host.start("ws://127.0.0.1:1/", 1_000, wait = 60_000)
        check(host.remaining() > 1_000) { "it wakes in ${host.remaining()} ms" }
        host.stop()
    },
    "a cleartext socket needs the permission of the app" to { host ->
        host.start("ws://secure.test/", 60_000)
        check("not permitted" in host.expect(FAILED))
    },
    "a certificate must name the host" to { host ->
        secure { server ->
            host.start(server.address("localhost", "wss"), 60_000)
            server.accept().use {
                val peer = Peer(it)
                host.expect(OPEN, 101)
                peer.put(TEXT, "safe")
                check(host.expect(MESSAGE) == "safe")
                host.stop()
                peer.closes(1000)
            }
            host.start(server.address(scheme = "wss"), 60_000)
            server.accept().use { runCatching { Peer(it) } }
            host.expect(FAILED)
        }
    },
)
