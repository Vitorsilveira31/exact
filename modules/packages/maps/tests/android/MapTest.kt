package exact.modules.exact_maps

import android.content.Context
import android.content.pm.ConfigurationInfo
import android.content.res.Configuration
import android.graphics.Insets
import android.os.Build
import android.os.Handler
import android.os.SystemClock
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.Window
import android.view.WindowInsets
import android.widget.FrameLayout
import android.widget.TextView
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import exact.android.ExactNativeInstance
import kotlin.math.abs
import org.json.JSONObject
import org.maplibre.android.MapLibre
import org.maplibre.android.maps.MapView
import org.maplibre.android.maps.Style
import org.maplibre.android.style.sources.GeoJsonSource
import org.maplibre.geojson.Polygon

private val sent = mutableListOf<JSONObject>()

private fun near(a: Double, b: Double) = abs(a - b) < 1e-4

/** The last region that arrived, and no other event. */
private fun region(): JSONObject {
    val events = sent.toList().also { sent.clear() }
    check(events.isNotEmpty()) { "no region arrived" }
    check(events.all { it.getString("exact:event") == "onregionchange" }) { "another event arrived: $events" }
    return events.last().getJSONArray("args").getJSONObject(0)
}

/** The only event, which has a text. */
private fun said(name: String): String {
    val event = sent.singleOrNull() ?: error("no single $name arrived: $sent")
    sent.clear()
    check(event.getString("exact:event") == name) { "$event is not $name" }
    return event.getJSONArray("args").getString(0)
}

private fun place(latitude: Double, longitude: Double) = """{"latitude":$latitude,"longitude":$longitude}"""

private val home = place(37.78, -122.42)
private val a = place(37.78, -122.44)
private val b = place(37.78, -122.40)
private val c = place(37.80, -122.42)

private fun line(id: String, z: Int, points: String = "$a,$b", more: String = "") =
    """{"id":"$id","coordinates":[$points],"color":"#d42e12","width":4,"zIndex":$z$more}"""

private fun area(id: String, z: Int, fill: String = "#64b5f680") = line(id, z, "$a,$b,$c", ""","fillColor":"$fill"""")

private fun marker(id: String, at: String, more: String = "") = """{"id":"$id","coordinate":$at,"label":"$id"$more}"""

/** What the map shows at some cameras, by the widths of its world. */
private fun regions() {
    fun bounds(longitude: Double, zoom: Double, width: Double, height: Double) =
        region(Camera(Place(0.0, longitude), zoom), width, height)
    val world = bounds(0.0, 0.0, 512.0, 256.0)
    check(world.west == -180.0 && world.east == 180.0) { "the whole world has the wrong edges" }
    val east = bounds(90.0, 0.0, 256.0, 256.0)
    check(east.west == 0.0 && east.east == 180.0) { "the edge on the antimeridian is not 180" }
    val across = bounds(180.0, 0.0, 256.0, 256.0)
    check(across.west == 90.0 && across.east == -90.0) { "the map across the antimeridian has the wrong edges" }
    val tall = bounds(0.0, 0.0, 256.0, 900.0)
    check(near(tall.north, 85.0511) && near(tall.south, -85.0511)) { "the edges lie past the world" }
}

private class Test(val map: ExactNativeInstance) {
    val frame = map.view as Frame
    val library get() = MapView.all.lastOrNull() ?: error("the map did not open")
    val pins get() = frame.children.filterIsInstance<TextView>()
    fun pin(name: String) = pins.single { it.contentDescription == name }

    fun props(center: String = home, zoom: Double = 12.0, more: Map<String, String> = emptyMap()) {
        map.setProps(mapOf("center" to center, "zoom" to "$zoom") + more)
        Window.draw()
        Handler.run()
        Window.draw()
    }

    fun tap(x: Float, y: Float, to: Float = x, pause: Long = 1000) {
        SystemClock.now += pause
        frame.dispatchTouchEvent(MotionEvent(MotionEvent.ACTION_DOWN, x, y))
        frame.dispatchTouchEvent(MotionEvent(MotionEvent.ACTION_UP, to, y))
    }
}

/** A window of 400 by 800 logical pixels whose lowest 34 belong to the system. The map is at its lower end. */
private fun open(): Test {
    val events = ExactNativeEvents({ _, text -> sent += JSONObject(text) }, { _, _, _ -> })
    val module = exactModule(ExactModuleContext(Context()))
    val create = module.views.getValue("Map")
    val bad = runCatching { create.create(module, mapOf("center" to place(91.0, 0.0), "zoom" to "4"), events) }
    check(bad.isFailure && sent.isEmpty()) { "an invalid first center opened a map" }
    val test = Test(create.create(module, mapOf("center" to home, "zoom" to "12"), events))
    Window.root = View(Context()).apply { width = 800; height = 1600 }
    Window.insets = WindowInsets(Insets.of(0, 48, 0, 68), Insets.of(0, 60, 0, 0))
    test.frame.run {
        attach()
        Window.draw()
        check(MapView.all.isEmpty()) { "the map opened without a size" }
        width = 800
        height = 640
        y = 960
        onVisibilityAggregated(true)
    }
    Window.draw()
    return test
}

/** Devices on which a map cannot start, or starts without a network. */
private fun poor() {
    fun fresh(): Test {
        MapView.all.clear()
        Window.later.clear()
        Window.observer.listeners.clear()
        return open()
    }

    ConfigurationInfo.version = 0x20000
    val old = fresh()
    check(MapView.all.isEmpty()) { "the map opened without OpenGL ES 3" }
    check("OpenGL ES 3" in said("unavailable")) { "a device without OpenGL ES 3 gave no reason" }
    old.props(place(40.0, 0.0))
    check(sent.isEmpty()) { "the reason came again" }
    old.frame.detach()
    ConfigurationInfo.version = 0x30000

    for ((mode, color) in listOf(0x21 to 0xff0f172a, 0x11 to 0xfff8fafc)) {
        Configuration.mode = mode
        check(fresh().library.options.cover == color.toInt()) { "a map without a style has another color in mode $mode" }
    }
    for (online in listOf(true, false)) for (styled in listOf(true, false)) for (gone in listOf(true, false)) {
        val test = fresh()
        val library = test.library
        library.ready!!.onMapReady(library.map)
        sent.clear()
        MapLibre.online = online
        if (styled) library.load(Style())
        if (gone) test.map.destroy()
        Window.later.forEach { it.run() }
        if (online || styled || gone) check(sent.isEmpty()) { "the map reported $sent" } else said("unavailable")
    }
    MapLibre.online = true
}

private fun camera(test: Test) {
    val library = test.library
    check(library.options.texture) { "the map ignores the clip of its parents" }
    check(library.calls == listOf("create", "start", "resume")) { "the map did not start: ${library.calls}" }
    check(sent.isEmpty()) { "a region arrived before the map" }
    library.ready!!.onMapReady(library.map)
    check(library.map.styleUrl == STYLE) { "the map has another style" }
    val settings = library.map.uiSettings
    check(!settings.isRotateGesturesEnabled && !settings.isTiltGesturesEnabled) { "a gesture can turn the map" }
    Handler.run()

    // 400 by 286 logical pixels of a world with 512 * 4096 of them.
    val first = region()
    val bounds = first.getJSONObject("bounds")
    check(first.getDouble("zoom") == 12.0) { "the zoom is wrong" }
    check(near(bounds.getDouble("west"), -122.45433) && near(bounds.getDouble("east"), -122.38567) &&
        near(bounds.getDouble("north"), 37.79940) && near(bounds.getDouble("south"), 37.76060)) { "the bounds are wrong: $bounds" }
    check(settings.logo == listOf(8, 8, 8, 76) && settings.attribution == listOf(184, 8, 8, 76)) { "the bar covers the logo" }

    // A card of 88 logical pixels.
    val card = mapOf("cameraPaddingBottom" to "88")
    test.props(more = card)
    val lifted = region()
    check(library.map.cameraPosition.padding!!.toList() == listOf(0.0, 0.0, 0.0, 244.0)) { "the card covers the center" }
    check(lifted.getJSONObject("center").getDouble("latitude") == 37.78) { "the card moved the center" }
    check(lifted.getJSONObject("bounds").getDouble("south") > bounds.getDouble("south")) { "the bounds reach under the card" }
    check(settings.logo[3] == 252) { "the card covers the logo" }
    test.props()
    region()

    // Two pans, whose regions the app sends back late.
    val moves = library.map.moved
    library.map.pan(37.79, -122.43, 13.0)
    Handler.run()
    region()
    library.map.pan(37.70, -122.50, 11.0)
    Handler.run()
    check(region().getJSONObject("center").getDouble("latitude") == 37.70) { "a pan reported another center" }
    test.props(place(37.79, -122.43), 13.0)
    test.props(place(37.70, -122.50), 11.0)
    check(library.map.moved == moves && sent.isEmpty()) { "a late echo moved the map" }
    test.props(place(37.79, -122.43), 13.0)
    check(library.map.moved == moves + 1) { "a return to an earlier place did not move the map" }
    region()
    library.map.pan(37.60, -122.60, 10.0)
    Handler.run()
    region()
    test.props(place(37.79, -122.43), 13.0, card)
    check(near(region().getJSONObject("center").getDouble("latitude"), 37.60)) { "the card undid a pan" }
    SystemClock.now += 5000
    test.props(place(37.60, -122.60), 10.0, card)
    check(sent.isEmpty()) { "the place of the map moved it" }
    test.props()
    region()

    test.props(place(91.0, 0.0))
    check("latitude" in said("unavailable")) { "an invalid center gave no reason" }
    check(library.map.cameraPosition.target!!.latitude == 37.78) { "an invalid center moved the map" }
    test.props(place(37.78, 540.0))
    said("unavailable")
    library.map.pan(37.78, 190.0, 12.0)
    Handler.run()
    check(near(region().getJSONObject("center").getDouble("longitude"), -170.0)) { "the longitude is past 180" }
    test.props(place(37.0, -100.0))
    region()
    test.props()
    region()
}

private fun paths(test: Test) {
    val library = test.library
    val both = mapOf("polygons" to "[${area("zone", 0)}]", "polylines" to "[${line("metro", 1)},${line("bus", 0)}]")
    test.props(more = both)
    library.failures.forEach { it.onDidFailLoadingMap("no network") }
    library.failures.forEach { it.onDidFailLoadingMap("no network") }
    check("style" in said("unavailable")) { "a style that fails gave no reason" }
    val style = Style()
    library.load(style)
    fun order() = style.layers.map { it.id }
    check(order() == listOf("exact-area-zone-fill", "exact-area-zone", "exact-line-bus", "exact-line-metro")) {
        "the paths have the wrong order: ${order()}"
    }
    val zone = style.sources.single { it.id == "exact-area-zone" } as GeoJsonSource
    val ring = (zone.geometry as Polygon).coordinates().single()
    check(ring.size == 4 && ring.first() == ring.last()) { "the area is not closed" }
    val fill = style.layers.first()
    check(fill.properties["fill-color"] == "rgba(100, 181, 246, 0.5019608)" ||
        "100" in fill.properties["fill-color"].toString()) { "the fill is ${fill.properties}" }

    val metro = style.layers.last()
    test.props(more = mapOf("polygons" to "[${area("zone", 2, "#ff000080")}]", "polylines" to both.getValue("polylines")))
    check(order() == listOf("exact-line-bus", "exact-line-metro", "exact-area-zone-fill", "exact-area-zone")) {
        "a new order did not arrive: ${order()}"
    }
    check(style.layers[1] === metro && zone.writes == 0 && zone in style.sources) { "a new order sent the points again" }
    check("255" in style.layers[2].properties["fill-color"].toString()) { "a new color did not arrive" }
    test.props(more = mapOf("polylines" to "[${line("metro", 1, "$a,$c")}]"))
    check(order() == listOf("exact-line-metro") && style.sources.size == 1) { "a removed path stayed" }
    check((style.sources.single() as GeoJsonSource).writes == 1) { "new points did not arrive" }
    val endless = line("x", 0).replace("\"zIndex\":0", "\"zIndex\":null")
    for (wrong in listOf("$endless,${line("y", 1)}", endless,
        line("", 0), line("x", 0, a), line("x", 0, "$a,$a"), line("x", 0).replace("#d42e12", "red"),
        line("x", 0).replace("\"width\":4", "\"width\":0"), line("x", 0) + "," + line("x", 1))) {
        test.props(more = mapOf("polylines" to "[$wrong]"))
        said("unavailable")
        check(order() == listOf("exact-line-metro")) { "an invalid path changed the map" }
    }
    val next = Style()
    repeat(2) { library.load(next) }
    check(next.layers.map { it.id } == listOf("exact-line-metro")) { "a new style lost the paths" }
}

private fun markers(test: Test) {
    fun show(vararg markers: String) = test.props(more = mapOf("markers" to "[${markers.joinToString()}]"))
    show(marker("flat", home))
    val flat = test.pin("flat")
    // The middle of what the bar leaves free.
    check(flat.translationX == 360f && flat.translationY == 254f) { "the marker is not on its place" }
    val place = flat.layoutParams as FrameLayout.LayoutParams
    check(place.gravity == (Gravity.LEFT or Gravity.TOP)) { "a right-to-left window mirrors the marker's place" }
    check(flat.getAccessibilityClassName() == "android.widget.Button" && flat.isFocusable) { "the marker is no button" }
    test.tap(400f, 286f)
    check(said("markerpress") == "flat") { "a tap has the wrong ID" }
    check(Window.held) { "the page took the pan" }
    test.tap(400f, 286f, to = 460f)
    test.tap(500f, 286f)
    check(sent.isEmpty()) { "a pan or a tap beside the marker pressed it" }
    flat.performClick()
    check(said("markerpress") == "flat") { "assistive technology cannot press the marker" }

    val double = "@2x.png"
    val picture = ""","image":"assets/shop$double","anchor":"bottom","title":"Shop, open""""
    show(marker("flat", home), marker("shop", home, "$picture,\"offsetX\":30"))
    val shop = test.pin("Shop, open")
    check(shop.measuredWidth == 80 && shop.measuredHeight == 120) { "the picture has the wrong size" }
    check(shop.translationX == 420f && shop.translationY == 166f) { "the picture does not stand on its place" }
    check(shop.text == "") { "the picture has the label" }
    check(test.pin("flat") === flat) { "the marker is a new view" }
    show(marker("flat", home), marker("shop", home, picture.replace("shop", "on")))
    check(test.pin("Shop, open") === shop) { "a new picture made a new view" }
    test.tap(400f, 270f)
    check(said("markerpress") == "shop") { "the lower marker took the tap" }
    show(marker("shop", home, picture), marker("flat", home))
    check(test.pins == listOf(shop, flat)) { "the markers are drawn in an old order" }
    val touches = test.library.touches.also { it.clear() }
    test.tap(400f, 270f)
    test.tap(400f, 270f, pause = 100)
    check(sent.size == 2) { "a quick press was lost" }
    check(sent.all { it.getJSONArray("args").getString(0) == "flat" }) { "the markers take taps in an old order" }
    sent.clear()
    val press = listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_CANCEL)
    check(touches == press + press) { "a press on a marker reached the map: $touches" }
    touches.clear()
    test.tap(700f, 100f)
    check(touches == listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) { "a tap beside the markers missed the map" }

    show(marker("shop", home, "$picture,\"collisionPriority\":1"), marker("flat", home))
    check(shop.visibility == View.INVISIBLE && flat.visibility == View.VISIBLE) { "two markers stand on each other" }
    test.tap(400f, 180f)
    check(sent.isEmpty()) { "a hidden marker took a tap" }
    show(marker("shop", home, "$picture,\"collisionPriority\":1,\"offsetX\":100"), marker("flat", home))
    check(shop.visibility == View.VISIBLE) { "the marker did not return" }
    show(marker("shop", home, "$picture,\"collisionPriority\":1"), marker("flat", home))
    show(marker("shop", home, picture), marker("flat", home))
    check(shop.visibility == View.VISIBLE) { "a marker without a priority is hidden" }

    test.library.map.pan(37.78, -122.4371661, 12.0)
    Window.draw()
    check(abs(flat.translationX - 560f) < 1) { "the marker did not follow the map" }
    Handler.run()
    region()
    for (wrong in listOf(
        marker("x", home, ""","image":"assets/none.png""""), marker("x", home, ""","image":"symbol:sf/map""""),
        marker("x", home, ""","collisionPriority":1000"""), marker("x", home, ""","collisionPriority":null"""),
        marker("x", home, ""","offsetX":null"""), marker("x", home, ""","offsetY":null"""),
        marker("x", place(0.0, 181.0)), marker("x", home) + "," + marker("x", a),
    )) {
        show(wrong)
        said("unavailable")
        check(test.pins.size == 2) { "an invalid marker changed the map" }
    }
    show(marker("flat", home))
    check(test.pins == listOf(flat)) { "a removed marker stayed" }
}

private fun covers(test: Test) {
    val library = test.library
    fun bottom() = library.map.cameraPosition.padding!![3]
    test.frame.y = 900
    Window.draw()
    check(bottom() == 8.0) { "the bar covers less of a higher map" }
    test.frame.y = 1000
    Window.draw()
    check(bottom() == 0.0) { "a map past the window kept its inset" }
    Build.VERSION.SDK_INT = 29
    test.frame.y = 961
    Window.draw()
    check(bottom() == 68.0) { "API 29 lost the inset" }
    test.frame.y = 0
    Window.draw()
    check(library.map.cameraPosition.padding!![1] == 60.0) { "the cutout covers the map" }
    Build.VERSION.SDK_INT = 36
}

fun main() {
    regions()
    val test = open()
    camera(test)
    paths(test)
    markers(test)
    covers(test)
    sent.clear()

    val library = test.library
    library.calls.clear()
    test.frame.onVisibilityAggregated(false)
    check(library.calls == listOf("pause", "stop")) { "a hidden map went on: ${library.calls}" }
    test.frame.onVisibilityAggregated(true)
    test.frame.detach()
    test.map.destroy()
    check(library.calls.takeLast(3) == listOf("pause", "stop", "destroy")) { "the surface stayed: ${library.calls}" }
    check(library !in test.frame.children && Window.observer.listeners.isEmpty()) { "the view kept the surface" }
    library.map.styleUrl = ""
    library.ready!!.onMapReady(library.map)
    check(library.map.styleUrl == "") { "the map came back after its end" }
    Handler.run()
    Window.draw()
    check(MapView.all.size == 1 && sent.isEmpty()) { "the map did something after its end" }
    poor()
    println("passed")
}
