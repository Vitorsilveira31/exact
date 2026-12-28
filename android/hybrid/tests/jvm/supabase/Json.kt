package org.json

class JSONException(message: String) : Exception(message)

/** The part of Android's JSON classes that the module uses. Android's jar has no code to run here. */
class JSONArray(internal val items: MutableList<Any?> = mutableListOf()) {
    constructor(text: String) : this((Reader(text).whole() as JSONArray).items)

    fun length() = items.size
    fun put(value: Any?) = apply { items.add(value) }
    fun getJSONObject(index: Int) = items[index] as JSONObject
    override fun toString() = items.joinToString(",", "[", "]", transform = ::written)
}

class JSONObject(private val members: MutableMap<String, Any?> = linkedMapOf()) {
    constructor(text: String) : this((Reader(text).whole() as JSONObject).members)

    companion object { @JvmField val NULL = Any() }

    val names get() = members.keys
    fun put(name: String, value: Any?) = apply { members[name] = value }
    fun has(name: String) = name in members
    fun isNull(name: String) = members[name] == null
    fun get(name: String): Any = members[name] ?: throw JSONException("No value for $name")
    fun getString(name: String) = get(name).toString()
    fun getLong(name: String) = get(name) as Long
    fun getJSONObject(name: String) = get(name) as JSONObject
    override fun toString() = members.entries.joinToString(",", "{", "}") { "${written(it.key)}:${written(it.value)}" }
}

private fun written(value: Any?): String {
    if (value !is String) return value.toString()
    return value.map { if (it in "\"\\" || it < ' ') "\\u%04x".format(it.code) else it.toString() }
        .joinToString("", "\"", "\"")
}

private class Reader(private val text: String) {
    private var at = 0

    fun whole() = value().also { if (at != text.length) throw JSONException("More text at $at") }

    private fun items(end: Char, item: () -> Unit) {
        at++
        while (text[at] != end) {
            item()
            if (text[at] == ',') at++
        }
        at++
    }

    private fun string(): String {
        val out = StringBuilder()
        while (text[++at] != '"') {
            if (text[at] == '\\') {
                check(text[++at] == 'u')
                out.append(text.substring(at + 1, at + 5).toInt(16).toChar())
                at += 4
            } else out.append(text[at])
        }
        at++
        return out.toString()
    }

    private fun value(): Any? = when (text[at]) {
        '{' -> JSONObject().also { items('}') { it.put(string().also { check(text[at++] == ':') }, value()) } }
        '[' -> JSONArray().also { items(']') { it.put(value()) } }
        '"' -> string()
        else -> {
            val word = text.substring(at).takeWhile { it.isLetterOrDigit() || it == '-' }.also { at += it.length }
            when (word) { "true" -> true; "false" -> false; "null" -> null; else -> word.toLong() }
        }
    }
}
