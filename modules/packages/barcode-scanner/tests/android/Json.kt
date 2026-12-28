package org.json

/** Keeps what a view sends, so that the test can read it. Android's jar has no code to run here. */
class JSONObject {
    companion object {
        @JvmField val NULL = Any()
        val sent = mutableListOf<JSONObject>()
    }

    private val members = mutableMapOf<String, Any?>()

    fun put(name: String, value: Any?) = apply {
        members[name] = value
        if (name == "args") sent.add(this)
    }
    operator fun get(name: String) = members.getValue(name)
    fun number(name: String) = members[name] as Double
}

class JSONArray(items: Collection<Any?>) {
    val items = items.toMutableList()

    constructor() : this(emptyList())
    /** The names in the text have no escapes. */
    constructor(text: String) : this(Regex("\"([^\"]*)\"").findAll(text).map { it.groupValues[1] }.toList())

    fun put(item: Any?) = apply { items.add(item) }
    fun length() = items.size
    fun getString(at: Int) = items[at] as String
}
