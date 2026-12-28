package exact.modules.exact_maps

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Color
import android.graphics.drawable.BitmapDrawable
import android.graphics.drawable.Drawable
import android.graphics.drawable.GradientDrawable
import android.util.TypedValue
import android.view.GestureDetector
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.widget.FrameLayout
import android.widget.TextView
import exact.android.ExactNativeEvents
import java.io.IOException
import org.json.JSONArray
import org.json.JSONObject
import org.maplibre.android.maps.Style
import org.maplibre.android.style.layers.FillLayer
import org.maplibre.android.style.layers.Layer
import org.maplibre.android.style.layers.LineLayer
import org.maplibre.android.style.layers.PropertyFactory
import org.maplibre.android.style.sources.GeoJsonSource
import org.maplibre.geojson.Geometry
import org.maplibre.geojson.LineString
import org.maplibre.geojson.Point
import org.maplibre.geojson.Polygon

private fun JSONArray.objects() = List(length(), ::getJSONObject)

private fun Map<String, String>.records(name: String) = this[name]?.let(::JSONArray)?.objects().orEmpty()

private fun JSONObject.text(name: String) = if (isNull(name)) null else getString(name)

/** NaN for a number that is not finite, which arrives as `null`. */
private fun JSONObject.number(name: String) = if (has(name)) optDouble(name) else null

/** `#rrggbb` or `#rrggbbaa`. */
private fun color(hex: String): Int? {
    if (!Regex("#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?").matches(hex)) return null
    val (red, green, blue) = List(3) { hex.substring(1 + 2 * it, 3 + 2 * it).toInt(16) }
    return Color.argb(if (hex.length == 9) hex.substring(7).toInt(16) else 255, red, green, blue)
}

/** A line, or an area with a [fill]. */
private data class Path(val id: String, val points: List<Place>, val stroke: Int, val fill: Int?, val width: Float) {
    val key = "exact-${if (fill == null) "line" else "area"}-$id"

    fun geometry(): Geometry {
        val line = points.map { Point.fromLngLat(it.longitude, it.latitude) }
        if (fill == null) return LineString.fromLngLats(line)
        return Polygon.fromLngLats(listOf(if (line.first() == line.last()) line else line + line.first()))
    }
}

/** A path on the map. Its layers keep their identity while they are in the style. */
private class Drawn(var path: Path) {
    val source = GeoJsonSource(path.key, path.geometry())
    val area = path.fill?.let { FillLayer("${path.key}-fill", path.key) }
    val line = LineLayer(path.key, path.key)
    val layers: List<Layer> = listOfNotNull(area, line)

    init { paint() }

    fun paint() {
        path.fill?.let { area?.setProperties(PropertyFactory.fillColor(it)) }
        line.setProperties(PropertyFactory.lineColor(path.stroke), PropertyFactory.lineWidth(path.width))
    }
}

private data class Marker(
    val id: String, val at: Place, val label: String, val name: String, val image: String?,
    val bottom: Boolean, val offsetX: Double, val offsetY: Double, val priority: Double,
)

internal class MapSurface(context: Context, events: ExactNativeEvents) : MapCamera(context, events) {
    private var paths = emptyList<Path>()
    private val drawn = LinkedHashMap<String, Drawn>()
    private val pins = LinkedHashMap<String, Pin>()
    private val pictures = HashMap<String, Bitmap>()
    private var moving = false
    private val taps = GestureDetector(context, object : GestureDetector.SimpleOnGestureListener() {
        override fun onSingleTapUp(event: MotionEvent): Boolean =
            pins.values.lastOrNull { it.covers(event.x, event.y) }?.performClick() ?: false
    }).apply {
        setIsLongpressEnabled(false)
        // Otherwise a second quick press is a double tap and presses nothing.
        setOnDoubleTapListener(null)
    }

    override fun layers(props: Map<String, String>): () -> Unit {
        val overlays = props.records("polygons") + props.records("polylines")
        require(overlays.all { it.optDouble("zIndex").isFinite() }) { "Use a finite zIndex." }
        val ordered = overlays.sortedBy { it.getDouble("zIndex") }.map(::path)
        require(ordered.distinctBy { it.key }.size == ordered.size) { "Use unique, nonempty overlay IDs." }
        val markers = props.records("markers").map(::marker)
        require(markers.distinctBy { it.id }.size == markers.size) { "Give each marker a unique ID and valid coordinates." }
        return {
            paths = ordered
            map?.style?.let(::styled)
            show(markers)
        }
    }

    private fun path(json: JSONObject): Path {
        val id = json.getString("id")
        require(id.isNotBlank()) { "Use unique, nonempty overlay IDs." }
        val points = json.getJSONArray("coordinates").objects().map(::placeOf)
        val stroke = color(json.getString("color"))
        val area = json.has("fillColor")
        val fill = if (area) color(json.getString("fillColor")) else null
        val width = json.optDouble("width").toFloat()
        require(stroke != null && (fill != null || !area) && width > 0 && width.isFinite() &&
            points.all { it.valid } && points.distinct().size >= if (area) 3 else 2) {
            "Check $id coordinates, hex colors and positive width."
        }
        return Path(id, points, stroke, fill, width)
    }

    private fun marker(json: JSONObject): Marker {
        val id = json.getString("id")
        val at = placeOf(json.getJSONObject("coordinate"))
        require(id.isNotBlank() && at.valid) { "Give each marker a unique ID and valid coordinates." }
        val priority = json.number("collisionPriority")
        val offsetX = json.number("offsetX") ?: 0.0
        val offsetY = json.number("offsetY") ?: 0.0
        require((priority == null || priority in 0.0..999.0) && offsetX.isFinite() && offsetY.isFinite()) {
            "Use a collisionPriority from 0 to 999 and finite offsets."
        }
        val image = json.text("image")
        if (image != null && image !in pictures) {
            pictures[image] = requireNotNull(picture(image)) { "Add $image to the app. On Android a marker image is a file under assets/." }
        }
        val label = json.getString("label").trim().ifEmpty { id }
        return Marker(
            id, at, label, json.text("title")?.trim().orEmpty().ifEmpty { label }, image,
            json.text("anchor") == "bottom", offsetX, offsetY, priority ?: Double.POSITIVE_INFINITY,
        )
    }

    /** A file of the app. One pixel is one logical pixel, or a half or a third if the name ends in `@2x` or `@3x`. */
    private fun picture(name: String): Bitmap? {
        if (!name.startsWith("assets/") || name.split('/').any { it == ".." }) return null
        val bitmap = try {
            context.assets.open("app_$name").use(BitmapFactory::decodeStream) ?: return null
        } catch (_: IOException) {
            return null
        }
        val scale = Regex("@([23])x\\.\\w+$").find(name)?.groupValues?.get(1)?.toInt() ?: 1
        return bitmap.apply { density = 160 * scale }
    }

    /** Puts the paths into the style, each on top of the one before it. */
    override fun styled(style: Style) {
        // A new style starts with nothing drawn.
        drawn.values.removeAll { style.getSource(it.path.key) == null }
        val next = paths.associateBy { it.key }
        drawn.values.filter { it.path.key !in next }.forEach {
            it.layers.forEach(style::removeLayer)
            style.removeSource(it.source)
            drawn.remove(it.path.key)
        }
        // Once the orders differ, every later path goes on top again and keeps its geometry.
        val before = drawn.keys.toList()
        var reorder = false
        paths.forEachIndexed { index, path ->
            val old = drawn.remove(path.key)
            reorder = reorder || before.getOrNull(index) != path.key
            if (old == null) {
                val new = Drawn(path)
                style.addSource(new.source)
                new.layers.forEach(style::addLayer)
                drawn[path.key] = new
                return@forEachIndexed
            }
            val was = old.path
            old.path = path
            if (was.points != path.points) old.source.setGeoJson(path.geometry())
            if (was != path) old.paint()
            if (reorder) for (layer in old.layers) {
                style.removeLayer(layer)
                style.addLayer(layer)
            }
            drawn[path.key] = old
        }
    }

    private fun show(markers: List<Marker>) {
        val ids = markers.mapTo(HashSet()) { it.id }
        pins.values.removeAll { pin -> (pin.marker.id !in ids).also { if (it) view.removeView(pin) } }
        for (marker in markers) {
            val pin = pins.getOrPut(marker.id) {
                Pin(context, marker) { events.event("markerpress", marker.id) }.also { it.draw(null); view.addView(it) }
            }
            val old = pin.marker
            pin.marker = marker
            if (old != marker) pin.draw(old)
        }
        // A later marker is drawn over an earlier one and takes its taps.
        if (pins.keys.toList() != markers.map { it.id }) for (marker in markers) {
            val pin = pins.remove(marker.id)!!
            pins[marker.id] = pin
            pin.bringToFront()
        }
        arrange()
    }

    override fun touched(event: MotionEvent) = taps.onTouchEvent(event)

    override fun destroy() {
        super.destroy()
        pins.clear()
        drawn.clear()
        pictures.clear()
    }

    override fun moved() {
        // Several moves can come before a frame.
        if (moving || pins.isEmpty()) return
        moving = true
        view.postOnAnimation {
            moving = false
            arrange()
        }
    }

    /** Puts each marker on its place, and hides those that a more important one covers. */
    private fun arrange() {
        val projection = map?.projection
        for (pin in pins.values) {
            val at = projection?.toScreenLocation(pin.marker.at.point)
            if (at == null) pin.visibility = View.INVISIBLE else pin.move(at.x, at.y)
        }
        if (projection == null) return
        val kept = ArrayList<Pin>()
        for (pin in pins.values.sortedByDescending { it.marker.priority }) {
            val covered = pin.marker.priority.isFinite() && kept.any(pin::meets)
            if (!covered) kept.add(pin)
            pin.visibility = if (covered) View.INVISIBLE else View.VISIBLE
        }
    }

    /** A button at a place: a picture of the app, or the label on a pill. */
    private inner class Pin(context: Context, var marker: Marker, press: () -> Unit) : TextView(context) {
        init {
            isFocusable = true
            setOnClickListener { press() }
            isSingleLine = true
            setTextColor(Color.BLACK)
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f)
            gravity = Gravity.CENTER
            val side = (10 * density).toInt()
            setPadding(side, 0, side, 0)
            minimumHeight = (32 * density).toInt()
        }

        /** The map gets the touch, so that a pan can start here. The frame finds the marker of a tap. */
        override fun onTouchEvent(event: MotionEvent) = false

        override fun getAccessibilityClassName(): CharSequence = "android.widget.Button"

        fun draw(old: Marker?) {
            val image = marker.image?.let(pictures::getValue)
            if (old == null || old.image != marker.image) {
                background = image?.let { BitmapDrawable(resources, it) } ?: pill()
            }
            text = if (image == null) marker.label else ""
            contentDescription = marker.name
            val metrics = resources.displayMetrics
            val width = image?.getScaledWidth(metrics) ?: FrameLayout.LayoutParams.WRAP_CONTENT
            val height = image?.getScaledHeight(metrics) ?: FrameLayout.LayoutParams.WRAP_CONTENT
            layoutParams = FrameLayout.LayoutParams(width, height, Gravity.LEFT or Gravity.TOP)
            // The place needs the size before the next layout.
            measure(spec(width), spec(height))
        }

        private fun spec(size: Int) = if (size < 0) 0 else MeasureSpec.makeMeasureSpec(size, MeasureSpec.EXACTLY)

        private fun pill(): Drawable = GradientDrawable().apply {
            cornerRadius = 16 * density
            setColor(Color.WHITE)
            setStroke(density.toInt().coerceAtLeast(1), 0x40000000)
        }

        fun move(x: Float, y: Float) {
            val up = if (marker.image != null && marker.bottom) measuredHeight.toFloat() else measuredHeight / 2f
            translationX = x - measuredWidth / 2f + (marker.offsetX * density).toFloat()
            translationY = y - up + (marker.offsetY * density).toFloat()
        }

        fun covers(x: Float, y: Float) = visibility == View.VISIBLE &&
            x >= translationX && x < translationX + measuredWidth && y >= translationY && y < translationY + measuredHeight

        fun meets(other: Pin) = translationX < other.translationX + other.measuredWidth &&
            other.translationX < translationX + measuredWidth &&
            translationY < other.translationY + other.measuredHeight &&
            other.translationY < translationY + measuredHeight
    }
}
