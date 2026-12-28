package exact.android

import android.content.ContextWrapper
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.InputStream
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.file.Files
import java.util.concurrent.CountDownLatch
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

/** Drives the client of `exact:http` against a server on loopback, as the worker of a session does. */
object AppHttpRequestTest {
    /** The first line, the header lines and the body of each request, one for each connection. */
    private val received = LinkedBlockingQueue<Triple<String, List<String>, String>>()
    private val waiting = CountDownLatch(1)
    private val client = AppHttpClient()
    private var calls = 0L

    private fun AppHttpClient.step(step: Int, id: Long, data: ByteArray) = step(step, id, ByteBuffer.wrap(data))

    @JvmStatic
    fun main(args: Array<String>) {
        val server = ServerSocket(0, 50, InetAddress.getByAddress(byteArrayOf(127, 0, 0, 1)))
        thread(isDaemon = true) {
            while (true) server.accept().let { thread(isDaemon = true) { it.use(::serve) } }
        }
        // No resolver knows this name: the client connects to the address that it is given.
        fun open(method: String, path: String, body: String = ""): Long =
            request(method, "http://named.example.invalid:${server.localPort}$path", body)

        repeat(2) {
            val (head, body) = answer(open("PUT", "/echo", "note"))
            equal(listOf(":status" to "201"), head.take(1))
            equal(listOf("a", "b"), head.filter { it.first == "X-Two" }.map { it.second }.sorted())
            equal("note", body)
            // The second request opens a connection of its own.
            val (first, headers, sent) = received.poll(20, TimeUnit.SECONDS)!!
            equal("PUT /echo HTTP/1.1", first)
            equal("note", sent)
            check("x-trace: abc" in headers) { headers }
            check("Connection: close" in headers) { headers }
            check("Host: named.example.invalid:${server.localPort}" in headers) { headers }
        }

        equal(":status" to "404", answer(open("GET", "/missing")).first[0])
        val (moved, _) = answer(open("GET", "/move"))
        equal(":status" to "302", moved[0])
        check("Location" to "/echo" in moved) { moved }
        equal(2, received.size)
        received.clear()

        // A lost connection fails the call. The server sees the request once.
        for (method in listOf("GET", "POST", "PUT", "DELETE")) {
            equal(":error" to "the connection was lost", answer(open(method, "/drop")).first[0])
            equal("$method /drop HTTP/1.1", received.poll(20, TimeUnit.SECONDS)!!.first)
            equal(null, received.poll(200, TimeUnit.MILLISECONDS))
        }

        val short = open("GET", "/short")
        equal(":status" to "200", pairs(client.step(2, short, ByteArray(0))!!)[0])
        val whole = runCatching { while (client.step(3, short, ByteArray(0))!!.isNotEmpty()) {} }.isSuccess
        // The platform's stream compares a body with its Content-Length on Android and from Java 25 on,
        // and not on Java 17 and 21.
        val java = System.getProperty("java.specification.version")!!.toInt()
        check(!whole || java < 25) { "a body that ends early must not look complete" }
        client.step(4, short, ByteArray(0))
        equal(":error", answer(open("GET", "/many")).first[0].first)
        received.clear()
        equal(":error" to "GET cannot have a body", answer(open("GET", "/echo", "x")).first[0])
        equal(0, received.size)

        val slow = open("GET", "/wait")
        // The client's own limit is 60 s.
        val end = System.nanoTime() + TimeUnit.SECONDS.toNanos(20)
        thread {
            waiting.await()
            client.step(4, slow, ByteArray(0))
        }
        equal(":error", answer(slow).first[0].first)
        check(System.nanoTime() < end) { "closing the request did not end it" }
        fun relays() = Thread.getAllStackTraces().keys.count { it.name == "exact-http-relay" }
        while (relays() > 0) {
            check(System.nanoTime() < end) { "${relays()} relay threads outlive their requests" }
            Thread.sleep(10)
        }
        findsTheFileOfAPart()
        namesTheFolderOfTheAppsFiles()
        println("AppHttpRequestTest passed")
    }

    /** The last step takes the name of an app file, for `exactBodyFrom`. */
    private fun findsTheFileOfAPart() {
        val folder = Files.createTempDirectory("app-http").toFile().canonicalFile
        val context = object : ContextWrapper(null) {
            override fun getCacheDir() = folder
            override fun getFilesDir() = File(folder, "files")
        }
        val clip = File(folder, "tmp/clip")
        checkNotNull(clip.parentFile).mkdir()
        clip.writeText("part")
        val client = appUploadClient(context)
        fun find(name: String) = client.step(5, 0, name.toByteArray())?.let { String(it) }
        equal(clip.path, find("app:/tmp/clip"))
        equal(null, find("app:/tmp/other"))
        equal(null, find("app:/tmp/../tmp/clip"))
    }

    /** The step after it takes no name, for `exactBodyTo`. The other steps stay with the client. */
    private fun namesTheFolderOfTheAppsFiles() {
        val context = object : ContextWrapper(null) {
            override fun getFilesDir() = File("/app/files")
        }
        val asked = ArrayList<Int>()
        val client = appDownloadClient(context, object : AppHttpClient() {
            override fun step(step: Int, id: Long, data: ByteBuffer): ByteArray? {
                asked.add(step)
                return null
            }
        })
        equal("/app/files/data", client.step(6, 0, ByteArray(0))?.let { String(it) })
        for (step in 0..5) equal(null, client.step(step, 1, ByteArray(0)))
        equal((0..5).toList(), asked)
    }

    private fun equal(expected: Any?, actual: Any?) = check(expected == actual) { "expected $expected, got $actual" }

    private fun request(method: String, url: String, body: String): Long {
        val frame = ByteBuffer.allocate(4096).putLong(body.length.toLong()).order(ByteOrder.LITTLE_ENDIAN)
        fun text(value: String) = value.toByteArray().let { frame.putInt(it.size).put(it) }
        frame.put(byteArrayOf(4, 127, 0, 0, 1)).putInt(1).putLong(++calls).putInt(0)
        listOf(method, url).forEach(::text)
        frame.putInt(1)
        listOf("x-trace", "abc", "").forEach(::text)
        client.step(0, calls, frame.array().copyOf(frame.position()))
        if (body.isNotEmpty()) client.step(1, calls, body.toByteArray())
        return calls
    }

    private fun answer(call: Long): Pair<List<Pair<String, String>>, String> {
        val head = pairs(client.step(2, call, ByteArray(0))!!)
        val body = ByteArrayOutputStream()
        while (head[0].first == ":status") {
            val part = client.step(3, call, ByteArray(0))!!
            if (part.isEmpty()) break
            body.write(part)
        }
        client.step(4, call, ByteArray(0))
        return head to body.toString()
    }

    private fun pairs(frame: ByteArray): List<Pair<String, String>> {
        val buffer = ByteBuffer.wrap(frame).order(ByteOrder.LITTLE_ENDIAN)
        fun text() = String(ByteArray(buffer.int).also(buffer::get))
        return List(buffer.int) { text() to text() }
    }

    private fun line(input: InputStream): String {
        val line = StringBuilder()
        while (true) {
            val next = input.read()
            if (next < 0 || next == '\n'.code) return line.toString().trimEnd('\r')
            line.append(next.toChar())
        }
    }

    private fun serve(socket: Socket) {
        val input = socket.getInputStream()
        val first = line(input)
        val headers = generateSequence { line(input).ifEmpty { null } }.toList()
        val length = headers.firstOrNull { it.startsWith("Content-Length: ") }?.substringAfter(": ")?.toInt() ?: 0
        val body = String(input.readNBytes(length))
        received.add(Triple(first, headers, body))
        fun send(status: String, fields: String, data: String, length: Int = data.length) =
            socket.getOutputStream().write("HTTP/1.1 $status\r\n${fields}Content-Length: $length\r\n\r\n$data".toByteArray())
        when (first.split(' ')[1]) {
            "/echo" -> send("201 Created", "X-Two: a\r\nX-Two: b\r\n", body)
            "/missing" -> send("404 Not Found", "", "nothing here")
            "/move" -> send("302 Found", "Location: /echo\r\n", "")
            "/short" -> send("200 OK", "", "abc", 12)
            "/many" -> send("200 OK", (1..300).joinToString("") { "X-$it: 1\r\n" }, "")
            "/wait" -> {
                waiting.countDown()
                input.read()
            }
        }
    }
}
