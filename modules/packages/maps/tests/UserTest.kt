package exact.modules.exact_maps

import android.content.Context
import android.content.res.AssetManager
import android.graphics.Insets
import android.view.View
import android.view.Window
import android.view.WindowInsets
import android.widget.FrameLayout
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import org.maplibre.android.maps.MapView
import org.maplibre.android.maps.Style
import org.maplibre.android.style.expressions.Expression
import org.maplibre.android.style.layers.CircleLayer
import org.maplibre.android.style.layers.FillLayer
import org.maplibre.android.style.layers.SymbolLayer
import org.maplibre.android.style.sources.GeoJsonSource
import org.maplibre.geojson.Point
import org.maplibre.geojson.Polygon

fun main() {
    val context = Context()
    val sent = mutableListOf<String>()
    val events = ExactNativeEvents({ _, text -> sent += text }, { _, _, _ -> })
    val module = exactModule(ExactModuleContext(context))
    val camera = mapOf("center" to """{"latitude":37.78,"longitude":-122.42}""", "zoom" to "12")
    fun position(longitude: Double, extra: String = "") =
        camera + ("users" to """[{"center":{"latitude":37.78,"longitude":$longitude}$extra}]""")
    val factory = module.views.getValue("Map")
    val refused = runCatching { factory.create(module, position(-122.42, ""","accuracy":-1"""), events) }.exceptionOrNull()
    check(refused is IllegalArgumentException && context.callbacks.isEmpty()) { "a refused position left a callback" }
    val map = factory.create(module, position(-122.42), events)
    val frame = map.view as Frame
    Window.root = View(context).apply { width = 800; height = 1600 }
    Window.insets = WindowInsets(Insets.NONE, Insets.NONE)
    frame.width = 800
    frame.height = 640
    frame.attach()
    frame.onVisibilityAggregated(true)
    Window.draw()
    val library = MapView.all.single()
    library.ready!!.onMapReady(library.map)
    val style = Style()
    library.load(style)
    val source = style.sources.single() as GeoJsonSource
    val label = frame.children.single { it.contentDescription == "My location" }
    val place = label.layoutParams as FrameLayout.LayoutParams
    for (rightToLeft in listOf(false, true)) {
        check(place.left(frame.width, rightToLeft) + label.translationX == 360f) { "a right-to-left window mirrors the position" }
    }
    val x = label.translationX
    val moves = library.map.moved
    check(source.features.size == 1)
    map.setProps(position(-122.42, ""","accuracy":0,"heading":360"""))
    check(source.features.single().getNumberProperty("heading").toInt() == 360)
    val east = position(-122.40, ""","accuracy":400,"heading":90""")
    map.setProps(east)
    check(label.translationX > x + 200 && library.map.moved == moves) { "position did not move independently" }
    val ring = (source.features.first().geometry() as Polygon).coordinates().single()
    check(ring.first() == ring.last() && kotlin.math.abs(ring.first().latitude() - 37.783597) < 0.00001)
    val dot = source.features.last()
    check((dot.geometry() as Point).longitude() == -122.40 && dot.getNumberProperty("heading").toInt() == 90)
    // The picture points north, and the layer turns it by the heading of a feature that has one.
    check(style.images.values.single().said == "240.0 60.0") { "the cone does not point north" }
    val cone = style.layers.filterIsInstance<SymbolLayer>().single { it.id == "exact-heading" }
    check(cone.properties["icon-image"] == "exact-heading") { "the position has no cone" }
    check(cone.properties["icon-rotate"].toString() == Expression.get("heading").toString()) { "the cone does not turn" }
    check(cone.shows.toString() == Expression.has("heading").toString()) { "a position without a heading has a cone" }
    check(cone.properties["icon-rotation-alignment"] == "map") { "the cone does not turn with the map" }
    // A circle layer draws a dot at each corner of a polygon that it gets.
    val kind = Expression.geometryType()
    val area = style.layers.filterIsInstance<FillLayer>().single()
    check(area.shows.toString() == Expression.neq(kind, Expression.literal("Point")).toString()) { "the area takes the dot" }
    val disk = style.layers.filterIsInstance<CircleLayer>().single()
    check(disk.shows.toString() == Expression.eq(kind, Expression.literal("Point")).toString()) { "the circle is a ring of dots" }
    for (degrees in listOf(0, 90)) {
        map.setProps(position(-122.40, ""","accuracy":400,"heading":$degrees"""))
        check(source.features.last().getNumberProperty("heading").toInt() == degrees)
    }
    map.setProps(position(-122.40, ""","accuracy":400"""))
    check(!source.features.last().hasProperty("heading")) { "the cone stayed" }
    map.setProps(east)
    val writes = source.writes
    map.setProps(east)
    check(source.writes == writes)
    for (bad in listOf("accuracy" to "-1", "accuracy" to "null", "accuracy" to "1e400", "heading" to "-1", "heading" to "361", "heading" to "null")) {
        sent.clear()
        map.setProps(position(-122.43, ""","${bad.first}":${bad.second}""") + ("zoom" to "8"))
        check(sent.singleOrNull()?.contains(bad.first) == true && source.writes == writes && library.map.moved == moves) {
            "invalid position changed the map: $bad"
        }
    }
    fun accuracy(latitude: Double, longitude: Double, meters: Double): List<Point> {
        val user = """{"center":{"latitude":$latitude,"longitude":$longitude},"accuracy":$meters}"""
        map.setProps(camera + ("users" to "[$user]"))
        val points = (source.features.first().geometry() as Polygon).coordinates().single()
        check(points.first() == points.last() && points.all { it.latitude().isFinite() && it.longitude().isFinite() })
        return points
    }
    accuracy(89.9926, 0.0, 822.8435937285961)
    for (sign in listOf(-1, 1)) {
        val polar = accuracy(sign * 84.0, 0.0, 900000.0)
        for (x in listOf(-180.0, 180.0)) check(Point.fromLngLat(x, sign * 90.0) in polar)
        val xs = accuracy(0.0, sign * 179.999, 400.0).map { it.longitude() }
        check(xs.max() - xs.min() < 0.01)
    }
    check(accuracy(0.0, 0.0, 22000000.0).size == 5)
    val dotColor = { style.layers.last().properties["circle-color"].toString() }
    val light = dotColor()
    map.setColors(true, null)
    check(dotColor() != light) { "the dot ignores the dark scheme" }
    map.setColors(false, 0xFF336699.toInt())
    check(dotColor() !in listOf(light, "") && style.images.getValue("exact-heading").fade?.center == 0xFF336699.toInt()) { "the dot ignores the accent of the page" }
    check(style.images.getValue("exact-heading").run { fade?.edge == 0x336699 && fade?.radius == width / 2f }) { "the cone does not fade" }
    // The points of a file and a later line stay below the position. An update of the same order moves no layer.
    AssetManager.texts["app_assets/places.geojson"] = """{"type":"FeatureCollection","features":[]}"""
    val points = position(-122.42) + ("points" to """[{"src":"assets/places.geojson"}]""")
    map.setProps(points)
    val end = System.nanoTime() + 10_000_000_000
    while (synchronized(Window.posted) { Window.posted.isEmpty() }) {
        check(System.nanoTime() < end) { "no file arrived" }
        Thread.sleep(1)
    }
    synchronized(Window.posted) { Window.posted.removeFirst() }.run()
    val spots = listOf("", "-count").map { "exact-points-assets/places.geojson$it" }
    check(style.layers.map { it.id } == spots + POSITION) { "the position is not above the points" }
    val changes = style.changes
    map.setProps(position(-122.41) + ("points" to points.getValue("points")))
    check(style.changes == changes) { "an update of the same order moved layers" }
    val line = """[{"id":"metro","coordinates":[{"latitude":37.78,"longitude":-122.42},{"latitude":37.78,"longitude":-122.40}],"color":"#d42e12","width":6,"zIndex":1}]"""
    map.setProps(points + ("polylines" to line))
    check(style.layers.map { it.id } == listOf("exact-line-metro") + spots + POSITION) { "the line is above the position" }
    map.setProps(position(-122.42))
    val next = Style()
    library.load(next)
    check(next.layers.size == 3 && next.images.size == 1)
    map.setProps(camera)
    check(next.layers.isEmpty() && next.sources.isEmpty() && label !in frame.children)
    // The library can lose its style, and the camera still moves.
    fun labels() = frame.children.filter { it.contentDescription == "My location" }
    val two = """[${listOf(-122.42, -122.41).joinToString { """{"center":{"latitude":37.78,"longitude":$it}}""" }}]"""
    map.setProps(camera + ("users" to two))
    check(labels().size == 2)
    library.map.style = null
    map.setProps(position(-122.41))
    val before = labels().first().translationX
    library.map.pan(37.78, -122.40, 12.0)
    check(labels().single().translationX < before) { "a label stayed without a style" }
    map.destroy()
    check(context.callbacks.isEmpty())
    println("passed")
}
