package exact.local.supabase

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.security.keystore.DeviceKeys
import exact.android.ExactActivityResult
import exact.android.ExactModuleContext
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import java.io.File
import java.io.IOException
import java.net.URL
import java.nio.file.Files
import java.security.Security
import java.util.UUID
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import javax.crypto.KeyGenerator
import javax.net.ssl.HttpsURLConnection
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

object SupabaseTest {
    @JvmStatic
    fun main(args: Array<String>) {
        Security.addProvider(DeviceKeys)
        val server = StandIn("project.supabase.co", "sb_publishable_test")
        URL.setURLStreamHandlerFactory { if (it == "https") server else null }
        for (exercise in listOf(::exercise, { Module(it, server).exercise() })) {
            val root = Files.createTempDirectory("guest").toFile()
            try {
                exercise(root)
            } finally {
                root.deleteRecursively()
            }
        }
    }

    private fun exercise(root: File) {
        val key = KeyGenerator.getInstance("AES").generateKey()
        val calls = mutableListOf<String>()
        var now = 100L
        var next: Tokens? = Tokens("guest", "access-1", "refresh-1", 160)
        var refuseSave = false
        var loseReply = false
        val api = object : Service {
            override fun authenticate(refresh: String?, started: Long): Tokens {
                check(started == now)
                calls.add(refresh ?: "signup")
                return next ?: throw IOException()
            }

            override fun revoke(access: String) {
                calls.add("logout $access")
                if (loseReply) throw IOException()
            }
        }
        fun launch() = BatchSession(root, { writing ->
            if (writing && refuseSave) throw IOException()
            key
        }, api) { now }
        fun write(login: String) = launch().request(login) {
            calls.add("insert ${it.access}")
            if (loseReply) throw IOException()
        }

        val login = launch().open(false)
        check(login.isNotEmpty() && login !in listOf("guest", "access-1", "refresh-1"))
        check(launch().open(false) == login)
        check(calls == listOf("signup"))
        val file = File(root, "session")
        check(!file.readBytes().decodeToString().contains("refresh-1"))

        next = Tokens("other", "access-2", "refresh-2", 300)
        check(runCatching { write(login) }.isFailure)
        next = Tokens("guest", "access-2", "refresh-2", 300)
        refuseSave = true
        check(runCatching { write(login) }.isFailure)
        check(calls == listOf("signup", "refresh-1", "refresh-1"))
        refuseSave = false
        calls.clear()

        // Losing the write reply must not lose the rotated session or replay the write.
        loseReply = true
        check(runCatching { write(login) }.isFailure)
        check(calls == listOf("refresh-1", "insert access-2"))
        loseReply = false
        write(login)
        check(calls.last() == "insert access-2" && calls.size == 3)
        now = 301
        next = Tokens("guest", "access-3", "refresh-3", 600)
        write(login)
        check(calls.takeLast(2) == listOf("refresh-2", "insert access-3"))

        check(launch().signOut(login))
        check(calls.last() == "logout access-3")
        calls.clear()
        check(launch().open(false).isEmpty())
        check(runCatching { write(login) }.isFailure)
        check(calls.isEmpty())
        val replacement = launch().open(true)
        check(replacement != login)
        check(runCatching { write(login) }.isFailure)
        check(runCatching { launch().signOut(login) }.isFailure)
        check(calls == listOf("signup"))
        now = 601
        next = Tokens("guest", "access-4", "refresh-4", 900)
        check(launch().signOut(replacement))
        check(calls.takeLast(2) == listOf("refresh-3", "logout access-4"))

        loseReply = true
        val unconfirmed = launch().open(true)
        check(!launch().signOut(unconfirmed))
        check(calls.last() == "logout access-4")
        check(launch().open(false).isEmpty())
        loseReply = false
        val offline = launch().open(true)
        now = 901
        next = null
        check(!launch().signOut(offline))
        check(calls.last() == "refresh-4")
        check(launch().open(false).isEmpty())

        file.writeBytes(file.readBytes().apply { this[0] = (this[0] + 1).toByte() })
        calls.clear()
        check(runCatching { launch().open(true) }.isFailure)
        check(calls.isEmpty())
    }
}

/** The app's calls, through the generated encoding, to a server that keeps what it is sent. */
private class Module(root: File, private val server: StandIn) {
    private val device = Context(root)
    private var session = ExactModuleContext(androidContext = device)
    private var answered: (Intent) -> Uri? = { error("No picker") }
    private var outcome = Activity.RESULT_OK

    private fun <T> call(operation: String, read: Arguments.() -> T, vararg arguments: Answer.() -> Unit): T {
        val lease = ExactModuleContext(androidContext = device, session = session)
        lease.launch = { intent ->
            val photo = answered(intent)
            if (photo == null) ExactActivityResult(Activity.RESULT_CANCELED, null)
            else ExactActivityResult(outcome, Intent("done").apply { data = photo })
        }
        val bytes = Answer().apply {
            list(listOf(Unit).take(arguments.size), 1) { record(arguments.size) { arguments.forEach { it() } } }
        }.finish()
        val reply = CompletableFuture<ByteArray>()
        val invoke = suspend {
            GeneratedLocalCalls().invoke(lease, "local/supabase", operation, bytes) { _, _, _, _ -> error("view") }
        }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) {
            it.fold(reply::complete, reply::completeExceptionally)
        })
        try {
            return Arguments(reply.get(20, TimeUnit.SECONDS)).run { read().also { end() } }
        } finally {
            lease.close()
        }
    }

    private fun value(text: String): Answer.() -> Unit = { text(text) }
    private fun Answer.note(note: Note) = record(2) { text(note.body); text(note.id) }
    private fun open(again: Boolean) = call("openSession", { text() }, { boolean(again) })
    private fun signOut(login: String) = call("signOut", { boolean() }, value(login))
    private fun list(login: String) = call("listNotes", {
        list(1000) { record(2) { text().let { body -> Note(text(), body) } } }
    }, value(login))
    private fun push(login: String, vararg bodies: String) =
        call("pushNotes", { boolean() }, { list(bodies.toList(), 1000) { text(it) } }, value(login))
    private fun update(login: String, note: Note) = call("updateNote", { boolean() }, value(login), { note(note) })
    private fun save(login: String, vararg notes: Note) =
        call("saveNotes", { boolean() }, value(login), { list(notes.toList(), 1000) { note(it) } })
    private fun remove(login: String, id: String) = call("removeNote", { boolean() }, value(id), value(login))
    private fun choose() = call("choosePhoto", { text() })
    private fun photos(login: String) = call("listPhotos", { list(1000) { text() } }, value(login))
    private fun address(login: String, name: String) = call("photoUrl", { text() }, value(login), value(name))
    /** The bytes that an image gets, or null when the server refuses it. */
    private fun shown(address: String) = (URL(address).openConnection() as HttpsURLConnection)
        .run { if (responseCode == 200) inputStream.readBytes() else null }
    private fun photo(operation: String, login: String, name: String) =
        call(operation, { boolean() }, value(login), value(name))
    private fun summarize(login: String) = call("summarizeNotes", { text() }, value(login))
    private fun describe(login: String, name: String) = call("describePhoto", { text() }, value(login), value(name))

    private fun refused(sent: Int, work: () -> Unit) {
        val before = server.requests.size
        check(runCatching(work).isFailure)
        check(server.requests.size - before == sent) { server.requests.drop(before) }
    }

    /** The session's thread would keep Java running after a failed check. */
    fun exercise() = try { run() } finally { session.close() }

    private fun run() {
        val first = open(false)
        val stranger = server.rows.let { StandIn.Row(UUID.randomUUID().toString(), "stranger", "private").also(it::add) }
        tables(first, stranger)
        images(first)
        launches(first)
        renewal()
        link()
    }

    private fun tables(login: String, stranger: StandIn.Row) {
        val quoted = "He said \"hi\",\n\\ and é😀"
        push(login, "older", quoted)
        val (newest, older) = list(login)
        check(newest.body == quoted && older.body == "older")
        check(update(login, Note(older.id, "edited")) && list(login)[1] == Note(older.id, "edited"))
        check(!update(login, Note(stranger.id, "taken")) && !remove(login, stranger.id))
        refused(1) { save(login, Note(older.id, "lost"), Note(stranger.id, "taken")) }
        check(stranger.body == "private" && list(login)[1].body == "edited")

        check(remove(login, older.id) && !remove(login, older.id) && !update(login, older))
        // A second try after a lost reply restores one row.
        server.loseReply = true
        refused(1) { save(login, older, newest) }
        save(login, older, newest)
        check(list(login).toSet() == setOf(older, newest) && server.rows.size == 3)

        for (id in listOf("", "1", "${older.id}&author=eq.stranger", "${older.id},", older.id.uppercase())) {
            refused(0) { update(login, Note(id, "body")) }
            refused(0) { remove(login, id) }
            refused(0) { save(login, Note(id, "body")) }
        }
        refused(0) { push(login) }
        refused(0) { push(login, *Array(101) { "body" }) }
        refused(0) { push(login, "") }
        refused(0) { update(login, Note(older.id, "x".repeat(2049))) }
        check(summarize(login) == "2 notes")
    }

    private fun picked(start: String, size: Int = 64) = Uri(start).also {
        device.contentResolver.photos[it] = start.toByteArray(Charsets.ISO_8859_1).copyOf(size)
    }

    private fun images(login: String) {
        val kept = File(device.cacheDir, "supabase-photos")
        val jpeg = "\u00ff\u00d8\u00ff\u00e0"
        answered = { check(it.action == "android.provider.action.PICK_IMAGES" && it.asked == listOf("image/*")); null }
        check(choose().isEmpty())
        outcome = Activity.RESULT_CANCELED
        answered = { picked(jpeg) }
        check(choose().isEmpty()) { "a closed picker chose a photo" }
        outcome = Activity.RESULT_OK
        Build.VERSION.SDK_INT = 32
        answered = {
            check(it.action == Intent.ACTION_OPEN_DOCUMENT && it.asked == listOf(Intent.CATEGORY_OPENABLE, "image/*"))
            picked(jpeg, 200_000)
        }
        val photo = choose()
        check(photo.endsWith(".jpg") && kept.list()!!.toList() == listOf(photo))

        server.loseReply = true
        refused(1) { photo("uploadPhoto", login, photo) }
        check(kept.list()!!.toList() == listOf(photo)) { "a failed upload keeps the photo" }
        check(photo("uploadPhoto", login, photo) && kept.list()!!.isEmpty())
        val stored = server.photos.values.single()
        check(stored.type == "image/jpeg" && stored.bytes.size == 200_000)
        // Without the picked file there is nothing to send, and an empty body would replace the photo.
        refused(0) { photo("uploadPhoto", login, photo) }
        check(photos(login) == listOf(photo) && describe(login, photo) == "image/jpeg, 200000 bytes")

        val plain = "https://project.supabase.co/storage/v1/object"
        val user = server.photos.keys.single().substringBefore('/')
        for (open in listOf("photos", "public/photos")) check(shown("$plain/$open/$user/$photo") == null)
        val address = address(login, photo)
        check(shown(address).contentEquals(stored.bytes)) { "the address does not show the photo" }
        server.links.clear()
        check(shown(address) == null)
        val renewed = address(login, photo)
        check(renewed != address && shown(renewed).contentEquals(stored.bytes))
        refused(1) { address(login, "0".repeat(64) + ".jpg") }

        val brands = listOf("heic", "heix", "hevc", "hevx", "mif1", "msf1")
        val types = mapOf("\u0089PNG\r\n\u001a\n" to "png", "RIFF\u0001\u0002\u0003\u0004WEBP" to "webp") +
            brands.associate { "\u0000\u0000\u0000\u0018ftyp$it" to "heic" }
        for ((start, type) in types) {
            answered = { picked(start) }
            val name = choose()
            check(name.endsWith(".$type") && photo("uploadPhoto", login, name))
            check(photo("removePhoto", login, name) && !photo("removePhoto", login, name))
        }
        for (uri in listOf(picked("GIF89a"), picked(jpeg, (10 shl 20) + 1), Uri("gone"))) {
            answered = { uri }
            refused(0) { choose() }
        }
        check(kept.list()!!.isEmpty()) { "a refused photo stays behind" }
        for (name in listOf("", "../$photo", "$photo/..", photo.replace("jpg", "gif"))) {
            refused(0) { photo("uploadPhoto", login, name) }
            refused(0) { photo("removePhoto", login, name) }
            refused(0) { describe(login, name) }
            refused(0) { address(login, name) }
        }
        refused(1) { describe(login, "0".repeat(64) + ".jpg") }
        check(photos(login) == listOf(photo))
    }

    /** A token that is about to end is renewed once, before the request that needs it. */
    private fun renewal() {
        server.lifetime = 30
        val login = open(true)
        server.lifetime = 3600
        server.requests.clear()
        push(login, "renewed")
        list(login)
        val sent = listOf("POST /auth/v1/token", "POST /rest/v1/notes", "GET /rest/v1/notes")
        check(server.requests == sent) { server.requests }
    }

    private fun link() {
        fun link(login: String, token: String) =
            call("linkApple", { boolean() }, value(token), value(login), value("test-nonce"))
        val login = open(false)
        check(!link(login, "taken"))
        check(open(false) == login && list(login).single().body == "renewed")
        for (token in listOf("wrong", "blocked", "unnamed", "changed")) refused(1) { link(login, token) }
        check(open(false) == login && list(login).single().body == "renewed")
        server.lifetime = 30
        check(link(login, "available"))
        session.close()
        session = ExactModuleContext(androidContext = device)
        server.lifetime = 3600
        server.requests.clear()
        check(open(false) == login)
        repeat(2) { check(call("renewSession", { boolean() }, value(login))) }
        check(server.requests == listOf("POST /auth/v1/token"))
        check(list(login).single().body == "renewed")
        check(signOut(login))
        refused(0) { link(login, "available") }
    }

    private fun launches(login: String) {
        session.close()
        check(runCatching { list(login) }.isFailure) { "a closed session answered" }
        session = ExactModuleContext(androidContext = device)
        check(open(false) == login && list(login).size == 2)
        answered = { picked("\u00ff\u00d8\u00ffleft") }
        choose()
        check(signOut(login) && !File(device.cacheDir, "supabase-photos").exists())
        refused(0) { list(login) }
        check(open(false).isEmpty())
        val next = open(true)
        check(list(next).isEmpty() && photos(next).isEmpty() && summarize(next) == "0 notes")
        refused(0) { photo("removePhoto", login, "0".repeat(64) + ".jpg") }
        check(signOut(next))
    }
}
