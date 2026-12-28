package exact.modules.exact_maps

import android.content.Context
import android.content.res.Configuration
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.PointF
import android.graphics.RectF
import android.graphics.Typeface
import android.os.Build
import exact.android.ExactNativeEvents
import java.io.FileNotFoundException
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.min
import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject
import org.maplibre.android.camera.CameraPosition
import org.maplibre.android.camera.CameraUpdateFactory
import org.maplibre.android.geometry.LatLng
import org.maplibre.android.maps.MapView
import org.maplibre.android.maps.Style
import org.maplibre.android.style.expressions.Expression
import org.maplibre.android.style.layers.CircleLayer
import org.maplibre.android.style.layers.PropertyFactory
import org.maplibre.android.style.layers.SymbolLayer
import org.maplibre.android.style.sources.GeoJsonOptions
import org.maplibre.android.style.sources.GeoJsonSource
import org.maplibre.geojson.Feature
import org.maplibre.geojson.FeatureCollection
import org.maplibre.geojson.Point

private const val HEX = "#[0-9a-f]{6}(?:[0-9a-f]{2})?"
private val COLOR = Regex("accentcolor|($HEX)|light-dark\\(\\s*($HEX)\\s*,\\s*($HEX)\\s*\\)", RegexOption.IGNORE_CASE)
private const val COUNT = "exact-count-"

private fun hex(text: String): Int {
    val value = text.substring(1).toLong(16)
    return if (text.length == 9) ((value shr 8) or ((value and 255) shl 24)).toInt() else value.toInt() or Color.BLACK
}

/** A point of a file. The library gets [shown], which leaves the other properties out. */
internal class Spot(val id: String, val shown: Feature, val properties: JSONObject?)

/** The points of a GeoJSON file (RFC 7946), each with its own ID. */
internal fun readPoints(text: String): List<Spot> {
    val file = try {
        // Java's reader takes a single word and an empty text too.
        if (text.trimStart().startsWith("[")) JSONArray(text).let { JSONObject() } else JSONObject(text)
    } catch (_: JSONException) {
        throw IllegalArgumentException("This is no JSON file")
    }
    val features = file.optJSONArray("features").takeIf { file.opt("type") == "FeatureCollection" }
    requireNotNull(features) { "Use a GeoJSON FeatureCollection of points" }
    val ids = HashSet<String>()
    return List(features.length()) { index ->
        val at = "Feature ${index + 1}"
        val feature = features.optJSONObject(index)
        val geometry = feature?.optJSONObject("geometry")
        require(feature?.opt("type") == "Feature" && geometry?.opt("type") == "Point") { "$at is no point" }
        val degrees = List(2) { (geometry?.optJSONArray("coordinates")?.opt(it) as? Number)?.toDouble() ?: Double.NaN }
        require(Place(degrees[1], degrees[0]).valid) { "$at needs coordinates in degrees, the longitude first" }
        val id = when (val id = feature?.opt("id")) {
            is String -> id.ifBlank { null }
            is Number -> id.toDouble().takeIf { it % 1 == 0.0 && abs(it) < 9007199254740992 }?.toLong()?.toString()
            else -> null
        }
        require(id != null && ids.add(id)) { "$at needs an id of its own beside its geometry, a text or a whole number" }
        val shown = Feature.fromGeometry(Point.fromLngLat(degrees[0], degrees[1])).apply { addStringProperty("id", id) }
        Spot(id, shown, feature?.optJSONObject("properties"))
    }
}

private data class Filter(val property: String, val values: Set<String>)

/** A file of points on the map. MapLibre draws all of them from one source, so none has a view. */
private class Points(val src: String, val cluster: Boolean) {
    var color = ""
    var filter: Filter? = null
    var spots: List<Spot>? = null
    var gone = false
    val key = "exact-points-$src"
    var drawn: Dots? = null

    fun shown(): FeatureCollection {
        val all = spots.orEmpty()
        val filter = filter ?: return FeatureCollection.fromFeatures(all.map { it.shown })
        return FeatureCollection.fromFeatures(all.filter { it.properties?.opt(filter.property) in filter.values }.map { it.shown })
    }
}

/** What a style shows of a file. Another style needs new objects. */
private class Dots(set: Points) {
    private val key = set.key
    var filter = set.filter
    val source = GeoJsonSource(key, set.shown(), GeoJsonOptions().withCluster(set.cluster).withClusterRadius(50))
    val circle = CircleLayer(key, key).apply {
        setProperties(
            PropertyFactory.circleRadius(Expression.raw("""["step",["coalesce",["get","point_count"],1],7,2,16,100,21,1000,27]""")),
            PropertyFactory.circleStrokeColor(Color.WHITE),
            PropertyFactory.circleStrokeWidth(2f),
        )
    }
    val count = SymbolLayer("$key-count", key).apply {
        setFilter(Expression.has("point_count"))
        setProperties(PropertyFactory.iconAllowOverlap(true), PropertyFactory.iconIgnorePlacement(true))
    }
}

internal class MapSurface(context: Context, events: ExactNativeEvents) : MapMarkers(context, events) {
    private var sets = emptyList<Points>()
    private var listening = false
    private var dark = context.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
    private var accent: Int? = null

    override fun setColors(dark: Boolean, accent: Int?) {
        this.dark = dark
        this.accent = accent
        paint()
    }

    override fun layers(props: Map<String, String>): () -> Unit {
        val before = sets
        val records = props["points"]?.let(::JSONArray)
        val next = List(records?.length() ?: 0) { index ->
            val json = records!!.getJSONObject(index)
            val src = json.getString("src")
            require(src.startsWith("https://") || src.startsWith("assets/") && src.split('/').none { it == ".." }) {
                "$src is no file of the app. Write the path of a GeoJSON file under assets/, or an https:// address."
            }
            val color = (json.opt("color") as? String ?: "AccentColor").lowercase()
            require(COLOR.matches(color)) { "Use AccentColor, a color such as #d42e12 or a light-dark() of two for map-points." }
            val filter = json.optJSONObject("filter")?.let { filter ->
                val values = filter.getJSONArray("values")
                Filter(filter.getString("property"), List(values.length(), values::getString).toSet())
            }
            Triple(src to (json.opt("cluster") == true), color, filter)
        }
        require(next.distinctBy { it.first.first }.size == next.size) { "Give each map-points its own src." }
        val rest = super.layers(props)
        return {
            sets = next.map { (place, color, filter) ->
                val same = before.find { it.src == place.first }
                val set = same?.takeIf { it.cluster == place.second } ?: Points(place.first, place.second).also {
                    it.spots = same?.spots
                    if (it.spots == null) load(it)
                }
                set.also { it.color = color; it.filter = filter }
            }
            for (old in before - sets.toSet()) {
                old.gone = true
                map?.style?.let { remove(old, it) }
            }
            rest()
        }
    }

    /** Reads the file away from the main thread, which gets the points. */
    private fun load(set: Points) {
        Thread {
            val answer = runCatching { readPoints(text(set.src)) }
            view.post {
                if (set.gone) return@post
                answer.onSuccess {
                    set.spots = it
                    map?.style?.let(::styled)
                }.onFailure { events.event("unavailable", "${set.src}: ${it.message}") }
            }
        }.start()
    }

    private fun text(src: String): String {
        if (!src.startsWith("https://")) return try {
            context.assets.open("app_$src").use { it.readBytes().decodeToString() }
        } catch (_: FileNotFoundException) {
            throw IOException("Add this file to `assets` in app.json")
        }
        val link = URL(src).openConnection() as HttpURLConnection
        link.connectTimeout = 15_000
        link.readTimeout = 15_000
        try {
            if (link.responseCode != 200) throw IOException("The server answered ${link.responseCode}")
            return link.inputStream.use { it.readBytes().decodeToString() }
        } finally {
            link.disconnect()
        }
    }

    override fun styled(style: Style) {
        super.styled(style)
        listen()
        val ready = sets.filter { it.spots != null }
        val layers = ready.flatMap { set ->
            val old = set.drawn.takeIf { style.getSource(set.key) != null }
            val drawn = old ?: Dots(set).also {
                style.addSource(it.source)
                style.addLayer(it.circle)
                style.addLayer(it.count)
                set.drawn = it
            }
            if (drawn.filter != set.filter) {
                drawn.filter = set.filter
                drawn.source.setGeoJson(set.shown())
            }
            listOf(drawn.circle, drawn.count)
        }
        // A line or an area that came later lies above the points.
        if (style.layers.takeLast(layers.size).map { it.id } != layers.map { it.id }) for (layer in layers) {
            style.removeLayer(layer)
            style.addLayer(layer)
        }
        paint()
    }

    private fun listen() {
        val map = map ?: return
        if (listening) return
        listening = true
        map.addOnMapClickListener(::press)
        val library = view.getChildAt(0) as MapView
        library.addOnStyleImageMissingListener { id -> if (id.startsWith(COUNT)) map.style?.addImage(id, number(id)) }
    }

    private fun paint() {
        for (set in sets) {
            val drawn = set.drawn ?: continue
            val (one, light, night) = COLOR.matchEntire(set.color)!!.destructured
            val color = one.ifEmpty { if (dark) night else light }.ifEmpty { null }?.let(::hex) ?: accent ?: systemAccent()
            val bright = Color.red(color) * 0.299 + Color.green(color) * 0.587 + Color.blue(color) * 0.114 > 160
            drawn.circle.setProperties(PropertyFactory.circleColor(color))
            drawn.count.setProperties(PropertyFactory.iconImage(Expression.raw(
                """["concat","$COUNT${if (bright) "black" else "white"}-",["to-string",["get","point_count_abbreviated"]]]""",
            )))
        }
    }

    /** The primary color of Material, as the rest of the app shows `AccentColor`. */
    private fun systemAccent() = when {
        Build.VERSION.SDK_INT >= 34 -> context.getColor(
            if (dark) android.R.color.system_primary_dark else android.R.color.system_primary_light)
        Build.VERSION.SDK_INT >= 31 -> context.getColor(
            if (dark) android.R.color.system_accent1_200 else android.R.color.system_accent1_600)
        else -> if (dark) 0xFFD0BCFF.toInt() else 0xFF6750A4.toInt()
    }

    /** A picture of a number needs no font from the style. */
    private fun number(id: String): Bitmap {
        val (ink, text) = id.removePrefix(COUNT).split('-', limit = 2)
        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = if (ink == "black") Color.BLACK else Color.WHITE
            textSize = 13 * density
            textAlign = Paint.Align.CENTER
            typeface = Typeface.DEFAULT_BOLD
        }
        val bitmap = Bitmap.createBitmap((48 * density).toInt(), (20 * density).toInt(), Bitmap.Config.ARGB_8888)
        bitmap.density = context.resources.displayMetrics.densityDpi
        Canvas(bitmap).drawText(text, bitmap.width / 2f, (bitmap.height - paint.ascent() - paint.descent()) / 2, paint)
        return bitmap
    }

    /** Sends the ID of the nearest point that the finger touches, or moves in until a cluster opens. */
    private fun press(at: LatLng): Boolean {
        val map = map ?: return false
        val drawn = sets.filter { it.drawn != null }
        val finger = map.projection.toScreenLocation(at)
        val reach = 12 * density
        val box = RectF(finger.x - reach, finger.y - reach, finger.x + reach, finger.y + reach)
        fun far(place: PointF) = hypot(place.x - finger.x, place.y - finger.y)
        val (set, feature) = drawn
            .flatMap { set -> map.queryRenderedFeatures(box, set.key).map { set to it } }
            .minByOrNull { (_, feature) -> far(map.projection.toScreenLocation(feature.place)) } ?: return false
        if (!feature.hasProperty("cluster_id")) {
            events.event("pointpress", feature.getStringProperty("id"))
            return true
        }
        val zoom = set.drawn?.source?.getClusterExpansionZoom(feature) ?: return false
        map.animateCamera(CameraUpdateFactory.newCameraPosition(
            CameraPosition.Builder(map.cameraPosition).target(feature.place).zoom(min(zoom, 22).toDouble()).build()))
        return true
    }

    private val Feature.place get() = (geometry() as Point).let { LatLng(it.latitude(), it.longitude()) }

    private fun remove(set: Points, style: Style) {
        val drawn = set.drawn?.takeIf { style.getSource(set.key) != null } ?: return
        style.removeLayer(drawn.count)
        style.removeLayer(drawn.circle)
        style.removeSource(drawn.source)
    }

    override fun destroy() {
        sets.forEach { it.gone = true }
        sets = emptyList()
        super.destroy()
    }
}
