package exact.local.supabase

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.net.URL
import java.net.URLStreamHandler
import java.security.cert.Certificate
import java.util.UUID
import javax.net.ssl.HttpsURLConnection
import org.json.JSONArray
import org.json.JSONObject

/** One project's Auth, `notes` table, `photos` bucket and two Functions, with the README's policies. */
class StandIn(private val host: String, private val key: String) : URLStreamHandler() {
    class Row(val id: String, val author: String, var body: String)
    class Photo(val type: String, val bytes: ByteArray)
    private class Refused(val status: Int, val body: String = "") : Exception()
    private class Session(val user: String, var guest: Boolean = true)

    val rows = mutableListOf<Row>()
    val photos = linkedMapOf<String, Photo>()
    val requests = mutableListOf<String>()
    /** Seconds each new access token lasts. */
    var lifetime = 3600L
    /** Lose the reply to the next request after doing what it asks. */
    var loseReply = false
    /** The photo that each signed address shows. */
    val links = mutableMapOf<String, Photo>()
    private val access = mutableMapOf<String, Session>()
    private val refresh = mutableMapOf<String, Session>()
    private var issued = 0

    override fun openConnection(url: URL) = Connection(url)

    private fun expect(holds: Boolean, status: Int = 400) { if (!holds) throw Refused(status) }

    private fun grant(session: Session): String {
        val number = ++issued
        access["access-$number"] = session
        refresh["refresh-$number"] = session
        val user = JSONObject().put("id", session.user).put("is_anonymous", session.guest)
        return JSONObject().put("access_token", "access-$number").put("refresh_token", "refresh-$number")
            .put("expires_in", lifetime).put("user", user).toString()
    }

    /** What a plain request gets, such as that of an image. The bucket is private. */
    private fun show(url: URL): ByteArray {
        val token = url.query?.removePrefix("token=")
        return (links["${url.path}?token=$token"] ?: throw Refused(400)).bytes
    }

    private fun ids(rows: List<Row>) = JSONArray().apply { rows.forEach { put(JSONObject().put("id", it.id)) } }

    private fun answer(call: Connection, body: ByteArray): String {
        expect(call.url.host == host && call.getRequestProperty("apikey") == key, 401)
        fun json() = JSONObject(body.decodeToString()).also { expect(call.getRequestProperty("Content-Type") == "application/json") }
        val path = call.url.path
        val query = call.url.query
        val prefer = call.getRequestProperty("Prefer")
        val route = "${call.requestMethod} $path"
        if (route == "POST /auth/v1/signup") return grant(Session(UUID.randomUUID().toString()))
        if (route == "POST /auth/v1/token" && query != "grant_type=id_token") {
            expect(query == "grant_type=refresh_token")
            return grant(refresh.remove(json().getString("refresh_token")) ?: throw Refused(400))
        }
        val token = call.getRequestProperty("Authorization")?.removePrefix("Bearer ")
        val session = access[token] ?: throw Refused(401)
        val user = session.user
        fun visible() = rows.filter { it.author == user }
        fun named(): List<Row> {
            expect(query.startsWith("select=id&id=eq.") && prefer == "return=representation")
            return visible().filter { it.id == query.removePrefix("select=id&id=eq.") }
        }
        return when {
            route == "POST /auth/v1/token" -> {
                val claim = json()
                expect(claim.getString("provider") == "apple" && claim.get("link_identity") == true)
                expect(claim.getString("nonce") == "test-nonce")
                expect(call.getRequestProperty("X-Supabase-Api-Version") == "2024-01-01")
                when (claim.getString("id_token")) {
                    "taken" -> throw Refused(422, """{"code":"identity_already_exists"}""")
                    "changed" -> grant(Session(UUID.randomUUID().toString(), guest = false))
                    "blocked" -> throw Refused(422, "<html></html>")
                    "unnamed" -> throw Refused(422, "{}")
                    "available" -> grant(session.apply { guest = false })
                    else -> throw Refused(422, """{"code":"validation_failed"}""")
                }
            }
            route == "POST /auth/v1/logout" -> {
                expect(query == "scope=local")
                access.values.removeAll { it === session }
                refresh.values.removeAll { it === session }
                ""
            }
            route == "GET /rest/v1/notes" -> {
                expect(query == "select=id,body&order=created.desc,id.desc&limit=100")
                val page = visible().asReversed().take(100)
                JSONArray().apply { page.forEach { put(JSONObject().put("id", it.id).put("body", it.body)) } }.toString()
            }
            route == "POST /rest/v1/notes" -> {
                val sent = JSONArray(body.decodeToString()).let { list -> (0 until list.length()).map(list::getJSONObject) }
                val merge = query == "on_conflict=id" && prefer == "resolution=merge-duplicates"
                expect(merge || query == null && prefer == null)
                for (note in sent) expect(note.names == if (merge) setOf("id", "body") else setOf("body"))
                // The whole batch is one statement, so a refused row refuses the others.
                val known = sent.map { note -> rows.find { merge && it.id == note.getString("id") } }
                expect(known.all { it == null || it.author == user }, 403)
                for ((note, row) in sent zip known) {
                    if (row != null) row.body = note.getString("body")
                    else rows.add(Row(if (merge) note.getString("id") else UUID.randomUUID().toString(), user, note.getString("body")))
                }
                ""
            }
            route == "PATCH /rest/v1/notes" ->
                named().also { json().let { note -> it.forEach { row -> row.body = note.getString("body") } } }.let(::ids).toString()
            route == "DELETE /rest/v1/notes" -> named().also { rows.removeAll(it) }.let(::ids).toString()
            route == "POST /storage/v1/object/list/photos" -> {
                val asked = json()
                expect(asked.getLong("limit") == 100L && asked.getJSONObject("sortBy").getString("column") == "created_at")
                val folder = asked.getString("prefix")
                expect(folder == "$user/")
                val names = photos.keys.filter { it.startsWith(folder) }.reversed().map { it.removePrefix(folder) }
                // The dashboard leaves this file in a folder it makes.
                JSONArray().apply { (names + ".emptyFolderPlaceholder").forEach { put(JSONObject().put("name", it)) } }.toString()
            }
            route.startsWith("POST /storage/v1/object/photos/") -> {
                val name = path.removePrefix("/storage/v1/object/photos/")
                expect(name.startsWith("$user/"), 403)
                expect(name !in photos || call.getRequestProperty("x-upsert") == "true", 409)
                photos[name] = Photo(call.getRequestProperty("Content-Type"), body)
                JSONObject().put("Key", "photos/$name").toString()
            }
            route.startsWith("POST /storage/v1/object/sign/photos/") -> {
                val name = path.removePrefix("/storage/v1/object/sign/photos/")
                expect(name.startsWith("$user/") && json().getLong("expiresIn") in 1..3600L)
                val signed = "/object/sign/photos/$name?token=${UUID.randomUUID()}"
                links["/storage/v1$signed"] = photos[name] ?: throw Refused(400)
                JSONObject().put("signedURL", signed).toString()
            }
            route == "DELETE /storage/v1/object/photos" -> {
                val paths = (json().get("prefixes") as JSONArray).items.map { it as String }
                val gone = paths.filter { it.startsWith("$user/") && photos.remove(it) != null }
                JSONArray().apply { gone.forEach { put(JSONObject().put("name", it)) } }.toString()
            }
            route == "POST /functions/v1/summarize-notes" -> {
                json()
                JSONObject().put("text", "${visible().size} notes").toString()
            }
            route == "POST /functions/v1/describe-photo" -> {
                val photo = photos[json().getString("path").also { expect(it.startsWith("$user/"), 403) }] ?: throw Refused(404)
                JSONObject().put("text", "${photo.type}, ${photo.bytes.size} bytes").toString()
            }
            else -> throw Refused(404)
        }
    }

    inner class Connection(url: URL) : HttpsURLConnection(url) {
        private val sent = ByteArrayOutputStream()
        /** A body of a fixed length goes out as it is written, so opening its stream sends the headers. */
        private val opened by lazy { requests.add("$requestMethod ${url.path}") }
        private val reply by lazy {
            opened
            check(doOutput == (requestMethod != "GET") || requestMethod == "DELETE") { "$requestMethod with body $doOutput" }
            if (doOutput) check(sent.size().toLong() == fixedContentLengthLong)
            val outcome = try {
                200 to if (requestMethod == "GET" && "/object/" in url.path) show(url)
                    else answer(this, sent.toByteArray()).encodeToByteArray()
            } catch (refused: Refused) { refused.status to refused.body.encodeToByteArray() }
            if (loseReply) {
                loseReply = false
                throw IOException("Connection reset")
            }
            outcome
        }

        /** Android's list has PATCH. Java's does not. */
        override fun setRequestMethod(name: String) {
            check(name in listOf("GET", "POST", "PATCH", "DELETE"))
            method = name
        }
        override fun getOutputStream() = sent.also { check(doOutput && opened) }
        override fun getResponseCode() = reply.first
        override fun getErrorStream() = ByteArrayInputStream(reply.second)
        override fun getInputStream() = ByteArrayInputStream(reply.second)
        override fun getHeaderField(name: String): String? = null
        override fun connect() = Unit
        override fun disconnect() = Unit
        override fun usingProxy() = false
        override fun getCipherSuite() = ""
        override fun getLocalCertificates(): Array<Certificate>? = null
        override fun getServerCertificates() = emptyArray<Certificate>()
    }
}
