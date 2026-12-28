package org.json

import com.google.gson.JsonArray
import com.google.gson.JsonElement
import com.google.gson.JsonNull
import com.google.gson.JsonObject
import com.google.gson.JsonParseException
import com.google.gson.JsonParser
import com.google.gson.JsonPrimitive

// Android's jar has no code to run here. Gson reads the text.
private fun element(value: Any?): JsonElement = when (value) {
    is JSONObject -> value.json
    is JSONArray -> value.json
    is Number -> JsonPrimitive(value)
    is String -> JsonPrimitive(value)
    else -> JsonNull.INSTANCE
}

private fun value(element: JsonElement?): Any? = when {
    element == null -> null
    element is JsonObject -> JSONObject(element)
    element is JsonArray -> JSONArray(element)
    element !is JsonPrimitive -> JSONObject.NULL
    element.isString -> element.asString
    element.isBoolean -> element.asBoolean
    else -> element.asDouble
}

private fun parse(text: String): JsonElement = try {
    JsonParser.parseString(text)
} catch (error: JsonParseException) {
    throw JSONException(error.message.orEmpty())
}

class JSONException(message: String) : Exception(message)

class JSONObject(val json: JsonObject) {
    companion object { @JvmField val NULL = Any() }

    constructor() : this(JsonObject())
    constructor(text: String) : this(parse(text) as? JsonObject ?: throw JSONException("no object"))

    override fun toString() = json.toString()
    fun put(name: String, value: Any?) = apply { json.add(name, element(value)) }
    fun has(name: String) = json.has(name)
    fun isNull(name: String) = json[name]?.isJsonNull != false
    fun getString(name: String): String = json[name].asString
    fun getDouble(name: String) = optDouble(name).also { if (it.isNaN()) throw JSONException("$name is not a number") }
    fun optDouble(name: String) = if (isNull(name)) Double.NaN else json[name].asDouble
    fun opt(name: String): Any? = value(json[name])
    fun optJSONObject(name: String) = opt(name) as? JSONObject
    fun optJSONArray(name: String) = opt(name) as? JSONArray
    fun getJSONObject(name: String) = JSONObject(json.getAsJsonObject(name))
    fun getJSONArray(name: String) = JSONArray(json.getAsJsonArray(name))
}

class JSONArray(val json: JsonArray) {
    constructor() : this(JsonArray())
    constructor(items: Collection<Any?>) : this(JsonArray().apply { items.forEach { add(element(it)) } })
    constructor(text: String) : this(parse(text) as? JsonArray ?: throw JSONException("no array"))

    fun put(item: Any?) = apply { json.add(element(item)) }
    fun length() = json.size()
    fun opt(at: Int): Any? = if (at < length()) value(json[at]) else null
    fun optJSONObject(at: Int) = opt(at) as? JSONObject
    fun getString(at: Int): String = json[at].asString
    fun getJSONObject(at: Int) = JSONObject(json[at].asJsonObject)
}
