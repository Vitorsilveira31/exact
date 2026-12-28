package org.json

class JSONException(message: String) : Exception(message)

/**
 * The part of Android's class that the provider uses. Android's jar has no code to run here.
 * As on Android, a member that is null reads as the text "null".
 */
class JSONObject(private val members: MutableMap<String, Any?> = linkedMapOf()) {
    constructor(text: String) : this(Reader(text).whole())

    companion object {
        @JvmField val NULL = object { override fun toString() = "null" }
    }

    private fun missing(name: String): Nothing = throw JSONException("No value for $name")
    fun isNull(name: String) = opt(name).let { it == null || it === NULL }
    fun opt(name: String) = members[name]
    fun length() = members.size
    fun put(name: String, value: Any?) = apply { members[name] = value }
    fun getString(name: String) = (members[name] ?: missing(name)).toString()
    fun optJSONObject(name: String) = members[name] as? JSONObject
    fun getJSONObject(name: String) = optJSONObject(name) ?: missing(name)
    override fun toString() = members.entries.joinToString(",", "{", "}") { "\"${it.key}\":${written(it.value)}" }
}

private fun written(value: Any?): String = when (value) {
    is String -> "\"$value\""
    is List<*> -> value.joinToString(",", "[", "]", transform = ::written)
    else -> value.toString()
}

/** Strings here have no escapes. */
private class Reader(private val text: String) {
    private var at = 0

    @Suppress("UNCHECKED_CAST")
    fun whole(): MutableMap<String, Any?> {
        if (peek() != '{') throw JSONException("Not an object")
        return members().also { if (at != text.trimEnd().length) throw JSONException("More text") }
    }

    private fun peek(): Char {
        while (text.getOrNull(at)?.isWhitespace() == true) at++
        return text.getOrNull(at) ?: throw JSONException("End of text")
    }

    private fun take(wanted: Char) { if (peek() != wanted) throw JSONException("No $wanted at $at"); at++ }

    private fun <T> items(end: Char, item: () -> T): List<T> {
        at++
        val found = mutableListOf<T>()
        while (peek() != end) { if (found.isNotEmpty()) take(','); found.add(item()) }
        at++
        return found
    }

    private fun members() = items('}') { string().also { take(':') } to value() }.toMap(linkedMapOf())
    private fun string(): String { take('"'); return text.substring(at, text.indexOf('"', at)).also { at += it.length + 1 } }

    private fun value(): Any? = when (peek()) {
        '{' -> JSONObject(members())
        '[' -> items(']', ::value)
        '"' -> string()
        else -> {
            val word = text.substring(at).takeWhile { it.isLetterOrDigit() || it == '-' }.also { at += it.length }
            when (word) { "true" -> true; "false" -> false; "null" -> JSONObject.NULL; else -> word.toLong() }
        }
    }
}
