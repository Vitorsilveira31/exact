package exact.local.supabase

import java.io.File
import org.json.JSONArray
import org.json.JSONObject

private const val NOTES = "/rest/v1/notes"
private const val STORAGE = "/storage/v1"
private const val BUCKET = "photos"
private const val PAGE = 100
private const val SLOW_REPLY = 60_000
private val NOTE_ID = Regex("[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}")

private fun members(vararg members: Pair<String, Any>) =
    JSONObject().apply { for ((name, value) in members) put(name, value) }

private fun <T> JSONArray.items(read: (JSONObject) -> T) = (0 until length()).map { read(getJSONObject(it)) }

private fun Supabase.sendJson(
    method: String, path: String, access: String, body: Any?, prefer: String? = null, wait: Int = 10_000,
) = send(method, path, access, body?.let { json(it.toString()) }, mapOf("Prefer" to prefer), wait)

private fun checked(body: String) = body.also { require(it.length in 1..2048) }

/** An ID goes into the address, so nothing but a UUID may pass. */
private fun one(id: String) = "$NOTES?select=id&id=eq.${id.also { require(it.matches(NOTE_ID)) }}"

/** The rows a write touched. Row security hides other users' rows, so the count can be zero. */
private fun Supabase.touched(method: String, id: String, access: String, body: JSONObject?) =
    JSONArray(sendJson(method, one(id), access, body, "return=representation")).length() == 1

internal fun Supabase.listNotes(access: String): List<Note> {
    val newest = "$NOTES?select=id,body&order=created.desc,id.desc&limit=$PAGE"
    return JSONArray(sendJson("GET", newest, access, null))
        .items { Note(it.getString("id"), it.getString("body")) }
}

internal fun Supabase.insertNotes(access: String, bodies: List<String>) {
    require(bodies.size in 1..PAGE)
    val rows = JSONArray()
    for (body in bodies) rows.put(members("body" to checked(body)))
    sendJson("POST", NOTES, access, rows)
}

internal fun Supabase.updateNote(access: String, note: Note) =
    touched("PATCH", note.id, access, members("body" to checked(note.body)))

/** Insert the notes, or replace those whose ID exists. Sending the same notes twice changes nothing. */
internal fun Supabase.saveNotes(access: String, notes: List<Note>) {
    require(notes.size in 1..PAGE && notes.all { it.id.matches(NOTE_ID) })
    val rows = JSONArray()
    for (note in notes) rows.put(members("id" to note.id, "body" to checked(note.body)))
    sendJson("POST", "$NOTES?on_conflict=id", access, rows, "resolution=merge-duplicates")
}

internal fun Supabase.removeNote(access: String, id: String) = touched("DELETE", id, access, null)

/** A photo is named after its content, so sending it again replaces the same object. */
internal fun Supabase.uploadPhoto(tokens: Tokens, photo: File) {
    // An empty body would replace a photo that has already arrived.
    check(photo.length() > 0) { "Choose the photo again" }
    val body = Body(PHOTO_TYPES.getValue(photo.extension), photo.length()) { output ->
        photo.inputStream().use { it.copyTo(output) }
    }
    val path = "$STORAGE/object/$BUCKET/${tokens.user}/${photo.name}"
    send("POST", path, tokens.access, body, mapOf("x-upsert" to "true"), SLOW_REPLY)
}

internal fun Supabase.listPhotos(tokens: Tokens): List<String> {
    val query = members(
        "prefix" to "${tokens.user}/",
        "limit" to PAGE,
        "offset" to 0,
        "sortBy" to members("column" to "created_at", "order" to "desc"),
    )
    return JSONArray(sendJson("POST", "$STORAGE/object/list/$BUCKET", tokens.access, query))
        .items { it.getString("name") }
        .filter { it.matches(PHOTO_NAME) }
}

/** The bucket is private, so an image needs a signed address. It ends with `expiresIn`, in seconds. */
internal fun Supabase.photoUrl(tokens: Tokens, photo: String): String {
    val path = "/object/sign/$BUCKET/${tokens.user}/${photoName(photo)}"
    val reply = JSONObject(sendJson("POST", "$STORAGE$path", tokens.access, members("expiresIn" to 3600)))
    val signed = reply.getString("signedURL")
    check(signed.startsWith("$path?token="))
    return origin + STORAGE + signed
}

internal fun Supabase.removePhoto(tokens: Tokens, photo: String): Boolean {
    val paths = members("prefixes" to JSONArray().put("${tokens.user}/${photoName(photo)}"))
    return JSONArray(sendJson("DELETE", "$STORAGE/object/$BUCKET", tokens.access, paths)).length() == 1
}

private fun Supabase.call(name: String, access: String, arguments: JSONObject): String {
    val reply = sendJson("POST", "/functions/v1/$name", access, arguments, wait = SLOW_REPLY)
    return JSONObject(reply).get("text") as String
}

internal fun Supabase.summarizeNotes(access: String) = call("summarize-notes", access, JSONObject())

internal fun Supabase.describePhoto(tokens: Tokens, photo: String) =
    call("describe-photo", tokens.access, members("path" to "${tokens.user}/${photoName(photo)}"))
