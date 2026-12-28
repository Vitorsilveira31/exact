package exact.modules.exact_maps

import android.content.Context
import android.content.res.Configuration
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.os.Build
import android.view.Gravity
import android.view.View
import android.widget.FrameLayout
import exact.android.ExactNativeEvents
import kotlin.math.*
import org.json.JSONArray
import org.json.JSONObject
import org.maplibre.android.maps.Style
import org.maplibre.android.style.expressions.Expression
import org.maplibre.android.style.layers.*
import org.maplibre.android.style.layers.PropertyFactory.*
import org.maplibre.android.style.sources.GeoJsonOptions
import org.maplibre.android.style.sources.GeoJsonSource
import org.maplibre.geojson.Feature
import org.maplibre.geojson.FeatureCollection
import org.maplibre.geojson.Point
import org.maplibre.geojson.Polygon

private const val PEOPLE = "exact-people"
private const val CONE = "exact-heading"
/** The layers of the position, which stay above those of the points. */
internal val POSITION = listOf("$PEOPLE-area", CONE, PEOPLE)

private data class Position(val at: Place, val radius: Double, val heading: Double?) {
    init {
        require(at.valid) { "Use degrees within latitude ±90 and longitude ±180." }
        require(radius.isFinite() && radius >= 0) { "Set accuracy to a nonnegative distance in meters" }
        require(heading == null || heading in 0.0..360.0) { "Set heading between 0 and 360 degrees" }
    }

    fun features(): List<Feature> {
        val dot = Feature.fromGeometry(Point.fromLngLat(at.longitude, at.latitude))
        heading?.let { dot.addNumberProperty("heading", it) }
        return if (radius == 0.0) listOf(dot) else listOf(Feature.fromGeometry(circle()), dot)
    }

    // Rotate the same 64 points on the sphere as the web map. Close a polar ring along the edge.
    private fun circle(): Polygon {
        val far = radius / 6371008.8
        fun point(x: Double, y: Double) = Point.fromLngLat(x, y)
        if (far >= PI) return Polygon.fromLngLats(listOf(listOf(
            point(-180.0, -90.0), point(180.0, -90.0), point(180.0, 90.0), point(-180.0, 90.0), point(-180.0, -90.0),
        )))
        val rad = PI / 180
        val north = at.latitude * rad
        val pole = if (north < 0) -1 else 1
        val ring = MutableList(64) { i ->
            val turn = i * PI / 32
            val toward = pole * sin(far) * cos(turn)
            val x = cos(north) * cos(far) - sin(north) * toward
            val y = sin(far) * sin(turn)
            val z = sin(north) * cos(far) + cos(north) * toward
            point(at.longitude + atan2(y, x) / rad, atan2(z, hypot(x, y)) / rad)
        }
        if (abs(north) + far >= PI / 2) {
            val latitude = ring.first().latitude()
            ring[0] = point(at.longitude + 180, latitude)
            ring += point(at.longitude - 180, latitude)
            ring += point(at.longitude - 180, pole * 90.0)
            ring += point(at.longitude + 180, pole * 90.0)
        }
        ring += ring.first()
        return Polygon.fromLngLats(listOf(ring))
    }
}

private fun JSONObject.number(name: String) = if (has(name)) optDouble(name) else null

private class People(val source: GeoJsonSource) {
    val area = FillLayer("$PEOPLE-area", PEOPLE).apply {
        setFilter(Expression.neq(Expression.geometryType(), Expression.literal("Point")))
        setProperties(fillOpacity(0.15f))
    }
    val cone = SymbolLayer(CONE, PEOPLE).apply {
        setFilter(Expression.has("heading"))
        setProperties(
            iconImage(CONE), iconRotate(Expression.get("heading")), iconRotationAlignment("map"), iconAllowOverlap(true),
            iconIgnorePlacement(true),
        )
    }
    val dot = CircleLayer(PEOPLE, PEOPLE).apply {
        setFilter(Expression.eq(Expression.geometryType(), Expression.literal("Point")))
        setProperties(circleRadius(7f), circleStrokeColor(Color.WHITE), circleStrokeWidth(3f))
    }
    val layers = listOf(area, cone, dot)
}

internal class MapSurface(context: Context, events: ExactNativeEvents) : MapContent(context, events) {
    private var positions = emptyList<Position>()
    private var drawn: List<Position>? = null
    private var people: People? = null
    private val labels = mutableListOf<View>()

    private var dark = context.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK == Configuration.UI_MODE_NIGHT_YES
    private var accent: Int? = null

    override fun setColors(dark: Boolean, accent: Int?) {
        super.setColors(dark, accent)
        this.dark = dark
        this.accent = accent
        map?.style?.let(::paint)
    }

    override fun layers(props: Map<String, String>): () -> Unit {
        val users = props["users"]?.let(::JSONArray)
        val next = List(users?.length() ?: 0) { index ->
            val item = users!!.getJSONObject(index)
            Position(placeOf(item.getJSONObject("center")), item.number("accuracy") ?: 0.0, item.number("heading"))
        }
        val rest = super.layers(props)
        return {
            positions = next
            rest()
            follow()
        }
    }

    override fun styled(style: Style) {
        super.styled(style)
        val live = people?.takeIf { style.getSource(PEOPLE) != null }
        if (live == null) drawn = null
        if (positions.isEmpty()) {
            if (live != null) {
                live.layers.forEach(style::removeLayer)
                style.removeSource(live.source)
            }
            people = null
            drawn = null
        } else if (drawn != positions) {
            val data = FeatureCollection.fromFeatures(positions.flatMap { it.features() })
            if (live == null) {
                val source = GeoJsonSource(PEOPLE, data, GeoJsonOptions())
                style.addSource(source)
                people = People(source).also { it.layers.forEach(style::addLayer) }
                paint(style)
            } else {
                live.source.setGeoJson(data)
            }
            drawn = positions
        }
        val layers = people?.layers.orEmpty()
        if (style.layers.takeLast(layers.size).map { it.id } != layers.map { it.id }) for (layer in layers) {
            style.removeLayer(layer)
            style.addLayer(layer)
        }
    }

    // Style layers have no accessibility nodes. Give TalkBack a target at each dot, also without a style.
    private fun follow() {
        while (labels.size > positions.size) view.removeView(labels.removeAt(labels.lastIndex))
        val projection = map?.projection ?: return
        while (labels.size < positions.size) {
            val size = (40 * density).toInt()
            val label = View(context).apply { contentDescription = "My location" }
            view.addView(label, 1, FrameLayout.LayoutParams(size, size, Gravity.LEFT or Gravity.TOP))
            labels += label
        }
        labels.forEachIndexed { index, label ->
            val point = projection.toScreenLocation(positions[index].at.point)
            label.translationX = point.x - 20 * density
            label.translationY = point.y - 20 * density
        }
    }

    override fun moved() {
        super.moved()
        follow()
    }

    private fun paint(style: Style) {
        val live = people ?: return
        val accent = accent ?: when {
            Build.VERSION.SDK_INT >= 34 -> context.getColor(
                if (dark) android.R.color.system_primary_dark else android.R.color.system_primary_light)
            Build.VERSION.SDK_INT >= 31 -> context.getColor(
                if (dark) android.R.color.system_accent1_200 else android.R.color.system_accent1_600)
            else -> if (dark) 0xFFD0BCFF.toInt() else 0xFF6750A4.toInt()
        }
        live.dot.setProperties(circleColor(accent))
        live.area.setProperties(fillColor(accent))
        val size = (72 * density).toInt()
        val bitmap = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888)
        bitmap.density = context.resources.displayMetrics.densityDpi
        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            shader = RadialGradient(size / 2f, size / 2f, size / 2f, accent, accent and 0xffffff, Shader.TileMode.CLAMP)
        }
        Canvas(bitmap).drawArc(RectF(0f, 0f, size.toFloat(), size.toFloat()), 240f, 60f, true, paint)
        style.addImage(CONE, bitmap)
    }

    override fun destroy() {
        labels.clear()
        people = null
        super.destroy()
    }
}
