package org.json

class JSONObject {
    private val rows = LinkedHashMap<String, Any>()
    fun put(name: String, value: Any) = apply { rows[name] = value }
    override fun toString() = rows.toString()
}
