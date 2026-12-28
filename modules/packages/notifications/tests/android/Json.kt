package org.json

/** The part of Android's class that the providers use, for objects without nested ones. Android's jar has no code to run here. */
class JSONObject(from: Map<*, *> = emptyMap<Any, Any>()) {
    companion object { @JvmField val NULL = Any() }

    private val members = LinkedHashMap<String, Any?>()

    init { for ((name, value) in from) members[name as String] = value }

    constructor(text: String) : this(PAIR.findAll(text).associate { plain(it.groupValues[1]) to read(it.groupValues[2]) })

    fun put(name: String, value: Any?) = apply { if (value == null) members.remove(name) else members[name] = value }
    fun opt(name: String) = members[name]
    fun getString(name: String) = members.getValue(name).toString()
    fun getLong(name: String) = members.getValue(name) as Long
    fun optBoolean(name: String) = members[name] == true
    override fun toString() = members.entries.joinToString(",", "{", "}") { (name, value) ->
        "${quoted(name)}:${if (value is String) quoted(value) else value}"
    }
}

private val PAIR = Regex(""""((?:[^"\\]|\\.)*)":("(?:[^"\\]|\\.)*"|[^,}]+)""")
private fun quoted(text: String) = "\"" + text.replace("\\", "\\\\").replace("\"", "\\\"") + "\""
private fun plain(text: String) = text.replace(Regex("""\\(.)"""), "$1")
private fun read(value: String): Any = when {
    value.startsWith('"') -> plain(value.substring(1, value.length - 1))
    value == "true" || value == "false" -> value == "true"
    else -> value.toLong()
}
