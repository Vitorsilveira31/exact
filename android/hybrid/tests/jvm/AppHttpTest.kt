package exact.android

import java.io.Closeable
import java.io.IOException
import java.io.InputStream
import java.lang.management.ManagementFactory
import java.net.CookieHandler
import java.net.CookieManager
import java.net.CookiePolicy
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.CompletableFuture
import java.util.concurrent.CountDownLatch
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import java.util.concurrent.TimeoutException
import kotlin.concurrent.thread

/** The host declares it beside its JNI calls. */
interface AuthFenceWaker

/**
 * Sends large and slow bodies through [AppHttpClient] to servers of this process. The arguments name each
 * seeded copy and the case that it has to fail. The copies wait [STILL_MS] for a byte to move.
 */
object AppHttpTest {
    private const val STILL_MS = 1_500
    private const val PIECE = 64 * 1024
    private val loopback = InetAddress.getByAddress(byteArrayOf(127, 0, 0, 1))
    private val body = ByteArray(32 * 1024 * 1024) { (it * 7 + it / 251).toByte() }

    private class Client(pkg: String) {
        private val type = Class.forName("$pkg.AppHttpClient")
        private val step = type.getMethod("step", Int::class.java, Long::class.java, ByteBuffer::class.java)
        private val client = type.getDeclaredConstructor().newInstance()

        @Volatile private var written = 0

        fun step(step: Int, data: ByteBuffer = ByteBuffer.allocate(0)): ByteArray? =
            this.step.invoke(client, step, 1L, data) as ByteArray?

        /** The sockets of the request, in the order in which it opened them. */
        @Suppress("UNCHECKED_CAST")
        fun sockets(): List<Closeable> {
            fun field(from: Any, name: String) =
                from.javaClass.getDeclaredField(name).run {
                    isAccessible = true
                    get(from)
                }
            val request = (field(client, "requests") as Map<Long, Any>).getValue(1)
            return field(request, "sockets") as List<Closeable>
        }

        fun open(url: String, size: Int) {
            val frame = ByteBuffer.allocate(256).putLong(size.toLong()).put(4).put(loopback.address)
            frame.order(ByteOrder.LITTLE_ENDIAN).putInt(1).putLong(1).putInt(0)
            for (text in listOf("PUT", url)) frame.putInt(text.length).put(text.toByteArray())
            frame.putInt(0).putInt(0)
            step(0, ByteBuffer.wrap(frame.array(), 0, frame.position()))
        }

        fun write(size: Int) {
            for (at in 0 until size step PIECE) {
                step(1, ByteBuffer.wrap(body, at, minOf(PIECE, size - at))) ?: return
                written++
            }
        }

        /** Goes on until a write fails, with more bytes than the buffers of two connections hold. */
        fun fill(url: String) {
            open(url, Int.MAX_VALUE)
            repeat(16) { write(body.size) }
        }

        /** Returns once no piece has gone out for a while, before [STILL_MS] ends the request. */
        fun awaitBlockedWrite() {
            do {
                val seen = written
                Thread.sleep(STILL_MS / 3L)
            } while (written != seen)
        }

        /** The status, or the reason why there is none. */
        fun head(): String {
            val head = ByteBuffer.wrap(step(2)!!).order(ByteOrder.LITTLE_ENDIAN)
            head.getInt()
            fun text() = String(ByteArray(head.getInt()).also { head.get(it) })
            text()
            return text()
        }

        fun put(url: String, size: Int): String {
            open(url, size)
            write(size)
            return head()
        }
    }

    private fun InputStream.upTo(size: Int): ByteArray {
        val read = ByteArray(size)
        var at = 0
        while (at < size) at += read(read, at, size - at).also { if (it < 0) return read.copyOf(at) }
        return read
    }

    private fun Socket.requestHead(): String {
        val head = StringBuilder()
        while (!head.endsWith("\r\n\r\n")) head.append(getInputStream().read().also { check(it >= 0) }.toChar())
        return head.toString()
    }

    private fun Socket.answer(status: String, length: Int = 0) =
        getOutputStream().write("HTTP/1.1 $status\r\nContent-Length: $length\r\n\r\n".toByteArray())

    /** Gives [use] the address of a server that takes one connection, and fails if a second one comes. */
    private fun serving(serve: (Socket) -> Unit, scheme: String = "http", use: (String) -> Unit) {
        ServerSocket(0, 5, loopback).use { server ->
            var error: Throwable? = null
            val worker = thread {
                try {
                    server.accept().use(serve)
                } catch (failed: IOException) {
                    error = failed
                }
            }
            use("$scheme://127.0.0.1:${server.localPort}/part")
            worker.join()
            error?.let { throw it }
            server.soTimeout = 100
            check(runCatching { server.accept() }.isFailure) { "the request went out twice" }
        }
    }

    private val cases = mapOf<String, (Client) -> Unit>(
        "a part arrives whole, also after a refusal" to { client ->
            val size = 5 * 1024 * 1024 + 3
            for (status in listOf("503", "200")) {
                serving({
                    check("Content-Length: $size\r\n" in it.requestHead())
                    check(it.getInputStream().upTo(size).contentEquals(body.copyOf(size))) { "the part changed" }
                    it.answer("$status Done")
                }) { url ->
                    check(client.put(url, size) == status)
                    client.step(4)
                }
            }
        },
        "the app hears a server that refuses before it has read the body" to { client ->
            val heard = CountDownLatch(1)
            serving({
                it.requestHead()
                it.getInputStream().upTo(100_000)
                it.answer("403 Forbidden")
                it.shutdownOutput()
                heard.await()
            }) { url ->
                client.put(url, body.size).let { check(it == "403") { it } }
                heard.countDown()
            }
        },
        "the parts of a body leave no copies behind" to { client ->
            val threads = ManagementFactory.getThreadMXBean() as com.sun.management.ThreadMXBean
            serving({
                it.requestHead()
                it.getInputStream().upTo(body.size)
                it.answer("200 OK")
            }) { url ->
                val before = threads.currentThreadAllocatedBytes
                check(client.put(url, body.size) == "200")
                val copied = threads.currentThreadAllocatedBytes - before
                check(copied < body.size / 8) { "$copied bytes" }
            }
        },
        "a lost network ends the body" to { client ->
            val lost = CountDownLatch(1)
            serving({
                it.requestHead()
                client.sockets().last().close()
                lost.await()
            }) { url ->
                client.fill(url)
                check(client.step(1, ByteBuffer.wrap(body, 0, 1)) == null) { "the body went on" }
                client.head().let { check(it == "the connection was lost") { it } }
                lost.countDown()
            }
        },
        "a server that stops reading ends the request" to { client ->
            serving({
                it.requestHead()
                Thread.sleep(3L * STILL_MS)
            }) { url ->
                client.fill(url)
                client.head().let { check("timed out" in it) { it } }
            }
        },
        "a body that keeps moving takes as long as it needs" to { client ->
            serving({
                it.requestHead()
                repeat(16) { _ ->
                    check(it.getInputStream().upTo(body.size / 16).size == body.size / 16)
                    Thread.sleep(200)
                }
                it.answer("200 OK")
            }) { url -> client.put(url, body.size).let { check(it == "200") { it } } }
        },
        "a response that keeps moving takes as long as it needs" to { client ->
            serving({
                it.requestHead()
                it.answer("200 OK", 5)
                repeat(5) { _ ->
                    Thread.sleep(STILL_MS / 3L)
                    it.getOutputStream().write(7)
                }
            }) { url ->
                check(client.put(url, 0) == "200")
                var read = 0
                while (read < 5) read += client.step(3)!!.size.also { check(it > 0) }
            }
        },
        "the app hears why TLS failed" to { client ->
            serving({
                it.getInputStream().read()
                it.answer("400 Bad Request")
            }, "https") { url -> client.put(url, 1000).let { check("SSL" in it || "TLS" in it) { it } } }
        },
        "a device sees its own name and nothing that the app did not write" to { client ->
            // A module can install one for the whole process.
            CookieHandler.setDefault(CookieManager(null, CookiePolicy.ACCEPT_ALL))
            try {
                repeat(2) {
                    serving({ socket ->
                        val head = socket.requestHead()
                        val device = "speaker.example:${socket.localPort}"
                        check(head.startsWith("PUT /part?volume=3 HTTP/1.1\r\n") && "Host: $device\r\n" in head) { head }
                        check("invalid" !in head && "Cookie" !in head && "Authorization" !in head) { head }
                        socket.answer("200 OK\r\nSet-Cookie: session=1")
                    }) { url ->
                        val status = client.put(url.replace("127.0.0.1", "speaker.example") + "?volume=3", 0)
                        check(status == "200") { status }
                        client.step(4)
                    }
                }
            } finally {
                CookieHandler.setDefault(null)
            }
        },
        "closing a request ends its blocked body" to { client ->
            val closed = CompletableFuture<List<Closeable>>()
            val ended = CountDownLatch(1)
            serving({
                it.requestHead()
                client.awaitBlockedWrite()
                val sockets = client.sockets()
                client.step(4)
                closed.complete(sockets)
                ended.await()
            }) { url ->
                client.fill(url)
                check(closed.get().all { it !is Socket || it.isClosed }) { "a connection stayed open" }
                ended.countDown()
            }
        },
    )

    /** Which of [names] fail for the copy in [pkg]. A blocked case counts as failed. */
    private fun failures(pkg: String, names: Collection<String>): List<String> = names.mapNotNull { name ->
        val case = cases.getValue(name)
        val worker = Executors.newSingleThreadExecutor { Thread(it).apply { isDaemon = true } }
        val client = Client(pkg)
        val result = worker.submit { case(client) }
        try {
            result.get(20, TimeUnit.SECONDS)
            null
        } catch (_: TimeoutException) {
            "$name: blocked"
        } catch (error: Exception) {
            "$name: ${error.cause}"
        } finally {
            client.step(4)
            worker.shutdownNow()
        }
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val real = failures("exact.android.real", cases.keys)
        check(real.isEmpty()) { "AppHttp: $real" }
        for ((seed, case) in args.toList().chunked(2)) {
            val found = failures("exact.android.$seed", listOf(case))
            println("$seed: $found")
            check(found.isNotEmpty()) { "$seed passed" }
        }
        println("AppHttpTest passed; refused ${args.size / 2} seeds")
    }
}
