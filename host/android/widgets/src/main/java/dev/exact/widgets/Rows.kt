package dev.exact.widgets

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

/**
 * The app's widget rows as its build wrote them (`res/raw/exact_widgets.json`, app/build.gradle.kts): each Android
 * widget's kind, title, description, preview props, privacy/secret flags, default preview dimensions, and configuration
 * parameters (`enum` and `entity`).
 */
internal class Row(
    val kind: String,
    val title: String,
    val description: String,
    val preview: String,
    val parameters: List<Parameter>,
    val requiresSecrets: Boolean = false,
    val defaultWidthDp: Float = 168f,
    val defaultHeightDp: Float = 180f,
) {
    sealed class Parameter(val name: String, val title: String) {
        class Enum(
            name: String,
            title: String,
            val default: String,
            val values: List<Pair<String, String>>,
        ) : Parameter(name, title)

        class Entity(
            name: String,
            title: String,
            val entity: String,
            val entityTitle: String,
        ) : Parameter(name, title)
    }

    /** The configuration a placement uses with no choices of its own: each enum's default and null for each entity. */
    fun defaults(): JSONObject = JSONObject().also { o ->
        for (p in parameters) {
            when (p) {
                is Parameter.Enum -> o.put(p.name, p.default)
                is Parameter.Entity -> o.put(p.name, JSONObject.NULL)
            }
        }
    }

    /**
     * Normalize [saved] against this row's current parameters into a deterministic, sorted-keys JSON string.
     * Unknown or removed parameters are dropped; removed enum choices fall back to their defaults; saved entity IDs
     * are kept even when the published content index no longer lists them (e.g., across sign-out).
     */
    fun canonicalize(saved: JSONObject?): String? {
        if (parameters.isEmpty()) return null
        val sb = StringBuilder("{")
        val ordered = parameters.sortedBy { it.name }
        for ((index, p) in ordered.withIndex()) {
            if (index > 0) sb.append(',')
            sb.append(JSONObject.quote(p.name)).append(':')
            when (p) {
                is Parameter.Enum -> {
                    val raw = saved?.takeIf { it.has(p.name) && !it.isNull(p.name) }?.optString(p.name)
                    val valid = raw?.takeIf { candidate -> p.values.any { it.first == candidate } } ?: p.default
                    sb.append(JSONObject.quote(valid))
                }
                is Parameter.Entity -> {
                    val raw = saved?.takeIf { it.has(p.name) && !it.isNull(p.name) }
                        ?.optString(p.name)
                        ?.takeIf { it.isNotEmpty() }
                    if (raw != null) sb.append(JSONObject.quote(raw)) else sb.append("null")
                }
            }
        }
        sb.append('}')
        return sb.toString()
    }

    companion object {
        fun all(context: Context): List<Row> {
            val id = context.resources.getIdentifier("exact_widgets", "raw", context.packageName)
            if (id == 0) return emptyList()
            val text = context.resources.openRawResource(id).use { it.readBytes().decodeToString() }
            val rows = JSONArray(text)
            return List(rows.length()) { parse(rows.getJSONObject(it)) }
        }

        fun of(context: Context, kind: String): Row? = all(context).firstOrNull { it.kind == kind }

        fun parse(o: JSONObject): Row {
            val parameters = o.optJSONObject("configuration")?.optJSONArray("parameters")
            val parsed = if (parameters == null) emptyList() else buildList {
                for (i in 0 until parameters.length()) {
                    val p = parameters.getJSONObject(i)
                    val name = p.getString("name")
                    val title = p.optString("title", name)
                    when (p.optString("type", if (p.has("entity")) "entity" else "enum")) {
                        "entity" -> {
                            val entity = p.optString("entity").takeIf { it.isNotEmpty() } ?: continue
                            val entityTitle = p.optString("entityTitle", entity).ifEmpty { entity }
                            add(Parameter.Entity(name, title, entity, entityTitle))
                        }
                        else -> {
                            val values = p.optJSONArray("values") ?: continue
                            val choices = List(values.length()) { j ->
                                values.getJSONObject(j).let { it.getString("value") to it.optString("title", it.getString("value")) }
                            }
                            if (choices.isEmpty()) continue
                            val default = p.optString("default", choices.first().first).ifEmpty { choices.first().first }
                            add(Parameter.Enum(name, title, default, choices))
                        }
                    }
                }
            }
            val kind = o.getString("kind")
            return Row(
                kind = kind,
                title = o.optString("title", kind).ifEmpty { kind },
                description = o.optString("description", ""),
                preview = o.optJSONObject("preview")?.toString() ?: "{}",
                parameters = parsed,
                requiresSecrets = o.optBoolean("requiresSecrets", false),
                defaultWidthDp = o.optDouble("defaultWidthDp", 168.0).toFloat().coerceAtLeast(60f),
                defaultHeightDp = o.optDouble("defaultHeightDp", 180.0).toFloat().coerceAtLeast(60f),
            )
        }
    }
}

/**
 * Reads published content-index entries from `filesDir/exact-content-index.json` written by `@exact/search-index`
 * so widget configuration offers the app's own entities without starting the app process.
 */
internal object ContentEntities {
    private const val MAX_INDEX_BYTES = 10L * 1024L * 1024L

    data class Entry(val id: String, val title: String, val description: String)

    /** Parse `exact-content-index.json` once (bounded at 10 MiB) and group entries by entity kind. */
    fun readAll(context: Context): Map<String, List<Entry>> {
        val file = File(context.filesDir, "exact-content-index.json")
        if (!file.isFile || file.length() > MAX_INDEX_BYTES) return emptyMap()
        val entries = runCatching { JSONObject(file.readText()).optJSONArray("entries") }.getOrNull()
            ?: return emptyMap()
        val grouped = LinkedHashMap<String, MutableList<Entry>>()
        for (i in 0 until entries.length()) {
            val e = entries.optJSONObject(i) ?: continue
            val kind = e.optString("kind")
            val id = e.optString("id")
            val title = e.optString("title")
            if (kind.isEmpty() || id.isEmpty() || title.isEmpty()) continue
            grouped.getOrPut(kind) { ArrayList() }
                .add(Entry(id = id, title = title, description = e.optString("description", "")))
        }
        return grouped
    }

    fun read(context: Context, entityKind: String): List<Entry> = readAll(context)[entityKind].orEmpty()

    fun filter(entries: List<Entry>, query: String): List<Entry> {
        val needle = query.trim()
        if (needle.isEmpty()) return entries
        return entries.filter {
            it.title.contains(needle, ignoreCase = true) ||
                it.description.contains(needle, ignoreCase = true)
        }
    }
}
