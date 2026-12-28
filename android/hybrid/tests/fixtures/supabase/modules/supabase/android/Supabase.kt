package exact.local.supabase

import java.io.ByteArrayOutputStream
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.net.URL
import javax.net.ssl.HttpsURLConnection
import org.json.JSONObject

internal class Body(val type: String, val size: Long, val writeTo: (OutputStream) -> Unit)

internal fun json(text: String): Body {
    val bytes = text.encodeToByteArray()
    return Body("application/json", bytes.size.toLong()) { it.write(bytes) }
}

private const val LINK = "/auth/v1/token?grant_type=id_token"
private class AlreadyLinked : IOException()
private const val REPLY_LIMIT = 4 shl 20

internal class Supabase(project: String, private val key: String) : Service {
    val origin = "https://$project.supabase.co"

    init {
        require(project.matches(Regex("[a-z0-9]+")) && key.startsWith("sb_publishable_"))
    }

    override fun authenticate(refresh: String?, started: Long): Tokens {
        val response = if (refresh == null) {
            send("POST", "/auth/v1/signup", null, json("""{"data":{}}"""))
        } else {
            val body = JSONObject().put("refresh_token", refresh)
            send("POST", "/auth/v1/token?grant_type=refresh_token", null, json(body.toString()))
        }
        return tokens(response, started, if (refresh == null) true else null)
    }

    fun linkApple(access: String, idToken: String, nonce: String, started: Long): Tokens? {
        require(idToken.isNotBlank() && nonce.isNotBlank())
        val body = JSONObject().put("provider", "apple").put("id_token", idToken)
            .put("nonce", nonce).put("link_identity", true)
        return try {
            val reply = send("POST", LINK, access, json(body.toString()), mapOf("X-Supabase-Api-Version" to "2024-01-01"))
            tokens(reply, started, false)
        } catch (_: AlreadyLinked) {
            null
        }
    }

    private fun tokens(response: String, started: Long, anonymous: Boolean?): Tokens {
        val reply = JSONObject(response)
        val user = reply.getJSONObject("user")
        val guest = user.get("is_anonymous") as Boolean
        check(anonymous == null || guest == anonymous)
        val expires = if (reply.isNull("expires_at")) {
            val lifetime = reply.getLong("expires_in")
            require(lifetime > 0)
            Math.addExact(started, lifetime)
        } else {
            reply.getLong("expires_at")
        }
        return Tokens(
            user.get("id") as String,
            reply.get("access_token") as String,
            reply.get("refresh_token") as String,
            expires,
        )
    }

    override fun revoke(access: String) {
        send("POST", "/auth/v1/logout?scope=local", access, json("{}"))
    }

    /** Send once and return the reply's text. A status outside 200 to 299 fails. */
    fun send(
        method: String,
        path: String,
        access: String?,
        body: Body?,
        headers: Map<String, String?> = emptyMap(),
        wait: Int = 10_000,
    ): String {
        val connection = URL(origin + path).openConnection() as HttpsURLConnection
        try {
            connection.instanceFollowRedirects = false
            connection.connectTimeout = 10_000
            connection.readTimeout = wait
            connection.useCaches = false
            connection.requestMethod = method
            connection.setRequestProperty("apikey", key)
            if (access != null) connection.setRequestProperty("Authorization", "Bearer $access")
            for ((name, value) in headers) if (value != null) connection.setRequestProperty(name, value)
            if (body != null) {
                connection.doOutput = true
                connection.setRequestProperty("Content-Type", body.type)
                connection.setFixedLengthStreamingMode(body.size)
                connection.outputStream.use(body.writeTo)
            }
            val status = connection.responseCode
            if (path == LINK && status == 422) {
                val error = connection.errorStream?.use { JSONObject(text(it)) }
                if (error?.get("code") == "identity_already_exists") throw AlreadyLinked()
            }
            if (status !in 200..299) throw IOException("Supabase returned HTTP $status")
            return connection.inputStream.use(::text)
        } finally {
            connection.disconnect()
        }
    }

    private fun text(input: InputStream): String {
        val bytes = ByteArrayOutputStream()
        val buffer = ByteArray(64 * 1024)
        while (true) {
            val count = input.read(buffer)
            if (count < 0) return bytes.toByteArray().decodeToString(throwOnInvalidSequence = true)
            if (bytes.size() + count > REPLY_LIMIT) throw IOException("The reply is larger than 4 MiB")
            bytes.write(buffer, 0, count)
        }
    }
}
