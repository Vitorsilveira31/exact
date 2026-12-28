package org.json

// Android's jar has no code to run here.
class JSONObject(internal val members: LinkedHashMap<String, Any?> = LinkedHashMap()) {
    companion object { @JvmField val NULL = object { override fun toString() = "null" } }

    fun put(name: String, value: Any?) = apply { members[name] = value }
    fun opt(name: String): Any? = members[name]
    override fun toString() = members.entries.joinToString(",", "{", "}") { (name, value) -> "${show(name)}:${show(value)}" }
}

class JSONArray internal constructor(internal val items: MutableList<Any?>) {
    constructor() : this(mutableListOf())
    constructor(text: String) : this((Reader(text).value() as JSONArray).items)

    fun put(value: Any?) = apply { items.add(value) }
    fun length() = items.size
    fun opt(at: Int): Any? = items.getOrNull(at)
    fun getString(at: Int): String = checkNotNull(items[at]).toString()
    fun optString(at: Int): String = opt(at)?.toString() ?: ""
    fun getJSONArray(at: Int) = items[at] as JSONArray
    fun getJSONObject(at: Int) = items[at] as JSONObject
    override fun toString() = items.joinToString(",", "[", "]", transform = ::show)
}

private fun show(value: Any?) =
    if (value is String) "\"" + value.replace("\\", "\\\\").replace("\"", "\\\"") + "\"" else value.toString()

private class Reader(private val text: String) {
    private var at = 0

    fun value(): Any = when (text[at]) {
        '{' -> JSONObject().also { made -> each('}') { val name = value() as String; at++; made.put(name, value()) } }
        '[' -> JSONArray().also { made -> each(']') { made.put(value()) } }
        '"' -> buildString {
            at++
            while (text[at] != '"') { if (text[at] == '\\') at++; append(text[at++]) }
            at++
        }
        else -> {
            val from = at
            while (at < text.length && text[at] !in ",]}") at++
            when (val word = text.substring(from, at)) {
                "null" -> JSONObject.NULL
                "true", "false" -> word == "true"
                else -> word.toDouble()
            }
        }
    }

    private fun each(end: Char, read: () -> Unit) {
        at++
        while (text[at] != end) { read(); if (text[at] == ',') at++ }
        at++
    }
}
