package exact.modules.exact_maps

import android.content.Context
import android.content.res.AssetManager
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Insets
import android.os.Build
import android.os.Handler
import android.view.View
import android.view.Window
import android.view.WindowInsets
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import java.io.File
import org.json.JSONArray
import org.json.JSONObject
import org.maplibre.android.geometry.LatLng
import org.maplibre.android.maps.MapView
import org.maplibre.android.maps.Style
import org.maplibre.android.style.sources.GeoJsonSource
import org.maplibre.geojson.Feature
import org.maplibre.geojson.Point

private val sent = mutableListOf<JSONObject>()

/** The only event besides those of the camera, which has a text. */
private fun said(name: String): String {
    val event = sent.singleOrNull { it.getString("exact:event") != "onregionchange" } ?: error("no single $name arrived: $sent")
    sent.clear()
    check(event.getString("exact:event") == name) { "$event is not $name" }
    return event.getJSONArray("args").getString(0)
}

private fun quiet() = sent.none { it.getString("exact:event") != "onregionchange" }

/** Every map reads a file as the shared table says. */
private fun table() {
    val table = JSONArray(File(System.getProperty("points")).readText())
    for (index in 0 until table.length()) {
        val case = table.getJSONObject(index)
        val read = runCatching { readPoints(case.getString("text")).map { it.id } }
        val name = case.getString("name")
        if (case.has("says")) {
            check(case.getString("says") in read.exceptionOrNull()?.message.orEmpty()) { "$name: the file gave $read" }
        } else {
            val ids = case.getJSONArray("ids").let { ids -> List(ids.length(), ids::getString) }
            check(read.getOrNull() == ids) { "$name: the file gave $read" }
        }
    }
}

private fun spot(id: String, longitude: Double, kind: String) =
    """{"type":"Feature","id":"$id","geometry":{"type":"Point","coordinates":[$longitude,37.78]},"properties":{"kind":"$kind"}}"""

private fun file(vararg spots: String) = """{"type":"FeatureCollection","features":[${spots.joinToString()}]}"""

private fun cluster(zoom: Int, longitude: Double) =
    Feature.fromGeometry(Point.fromLngLat(longitude, 37.78)).apply { addNumberProperty("cluster_id", zoom) }

fun main() {
    table()
    val files = AssetManager.texts
    files["app_assets/places.geojson"] = file(spot("a", -122.42, "cafe"), spot("b", -122.419, "bar"), spot("c", -122.40, "cafe"))
    files["app_assets/more.geojson"] = file(spot("d", -122.42, "cafe"))
    files["app_assets/bad.geojson"] = "{"

    val context = Context()
    val events = ExactNativeEvents({ _, text -> sent += JSONObject(text) }, { _, _, _ -> })
    val module = exactModule(ExactModuleContext(context))
    val camera = mapOf("center" to """{"latitude":37.78,"longitude":-122.42}""", "zoom" to "12")
    fun points(name: String, more: String = "") = """{"src":"assets/$name.geojson"$more}"""
    val places = points("places", ""","cluster":true""")
    val map = module.views.getValue("Map").create(module, camera + ("points" to "[$places]"), events)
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

    /** Waits for as many files as the map asked for. */
    fun arrive(count: Int = 1) = repeat(count) {
        val end = System.nanoTime() + 5_000_000_000
        while (synchronized(Window.posted) { Window.posted.isEmpty() }) {
            check(System.nanoTime() < end) { "no file arrived" }
            Thread.sleep(1)
        }
        synchronized(Window.posted) { Window.posted.removeFirst() }.run()
    }
    fun show(points: String, more: Map<String, String> = emptyMap()) {
        map.setProps(camera + ("points" to "[$points]") + more)
        Window.draw()
        Handler.run()
    }

    val style = Style()
    library.load(style)
    check(style.sources.isEmpty()) { "a source came before its file" }
    arrive()
    val source = style.sources.single() as GeoJsonSource
    fun ids(source: GeoJsonSource) = source.features.map { it.getStringProperty("id") }
    check(ids(source) == listOf("a", "b", "c")) { "the source lacks points" }
    check(source.features.all { it.properties()!!.size() == 1 }) { "the library got properties that it does not need" }
    check(source.options.cluster) { "the points are not in clusters" }

    // A filter sends the points to show, and the same filter sends nothing.
    fun cafes(more: String = "") = points("places", ""","cluster":true,"filter":{"property":"kind","values":["cafe"]}$more""")
    repeat(2) { show(cafes()) }
    check(ids(source) == listOf("a", "c")) { "the filter shows ${ids(source)}" }
    check(source.writes == 1) { "the same filter sent the points again" }
    check(library.map.moved == 1) { "the filter moved the map" }
    show(places)
    check(ids(source) == listOf("a", "b", "c")) { "the points did not return" }

    // The colors, by the scheme and the accent of the page.
    val (circle, count) = style.layers.toList()
    fun drawn() = circle.properties.getValue("circle-color").toString()
    fun ink() = count.properties.getValue("icon-image").toString()
    check(drawn() == color(android.R.color.system_primary_light)) { "the accent is ${drawn()}" }
    show(cafes(""","color":"light-dark(#a92d21, #ff9b9080)""""))
    check(drawn() == color(0xFFA92D21.toInt()) && "white" in ink()) { "the light color is ${drawn()} ${ink()}" }
    map.setColors(true, null)
    check(drawn() == color(0x80FF9B90.toInt()) && "black" in ink()) { "the dark color is ${drawn()} ${ink()}" }
    map.setColors(false, null)
    Build.VERSION.SDK_INT = 29
    show(places)
    check(drawn() == color(0xFF6750A4.toInt())) { "the accent of an old device is ${drawn()}" }
    Build.VERSION.SDK_INT = 36
    val shown = style.layers.toList()
    map.setColors(false, 0xFF336699.toInt())
    check(drawn() == color(0xFF336699.toInt()) && style.layers.toList() == shown) { "the accent of the page is ${drawn()}" }
    map.setColors(false, null)

    // The library asks for the picture of a number.
    library.missing.single().onStyleImageMissing("exact-count-black-1.2k")
    library.missing.single().onStyleImageMissing("cafe-15")
    val (name, picture) = style.images.entries.single()
    check(name == "exact-count-black-1.2k" && picture.said == "1.2k" && picture.ink == Color.BLACK) { "the number is ${picture.said}" }
    check(picture.density == 320) { "the number has the wrong size" }

    // The nearest one under the finger takes the press. A pixel is 8.6e-5 degrees here.
    val id = "exact-points-assets/places.geojson"
    library.map.rendered[id] = source.features.toList()
    fun press(longitude: Double) = library.map.clicks.single().onMapClick(LatLng(37.78, longitude))
    check(press(-122.4193) && said("pointpress") == "b") { "a press found another point" }
    check(!press(-122.41) && quiet()) { "a press beside the points found one" }
    library.map.rendered[id] = listOf(cluster(15, -122.41))
    check(press(-122.41) && quiet()) { "a cluster is no point" }
    check(library.map.cameraPosition.run { zoom == 15.0 && target!!.longitude == -122.41 }) { "the cluster did not open" }
    Handler.run()
    val region = sent.last().getJSONArray("args").getJSONObject(0)
    check(region.getDouble("zoom") == 15.0) { "the app did not hear of the move" }
    sent.clear()

    // A path that comes later stays below the points.
    val line = """[{"id":"x","coordinates":[{"latitude":1,"longitude":2},{"latitude":3,"longitude":4}],"color":"#000000","width":1,"zIndex":0}]"""
    show(places, mapOf("polylines" to line))
    check(style.layers.map { it.id } == listOf("exact-line-x", id, "$id-count")) { "a line lies above the points" }
    val next = Style()
    library.load(next)
    check(next.layers.map { it.id } == listOf("exact-line-x", id, "$id-count")) { "a new style lost the points" }

    // A second file, one that is wrong and one that is not there.
    show("$places,${points("more")}")
    arrive()
    check(next.sources.size == 2 && !(next.sources.last() as GeoJsonSource).options.cluster) { "the second file did not arrive" }
    show("$places,${points("bad")}")
    check(next.sources.size == 1 && next.layers.size == 2) { "a file that left stayed" }
    arrive()
    check("no JSON" in said("unavailable")) { "a bad file gave no reason" }
    show("$places,${points("none")}")
    arrive()
    check("app.json" in said("unavailable")) { "a file that is not packaged gave no reason" }
    for (wrong in listOf(
        points("places").replace("assets/", ""), points("../app"), points("places", ""","color":"red""""), "$places,$places",
    )) {
        show(wrong)
        said("unavailable")
        check(next.sources.size == 1) { "wrong points changed the map" }
    }

    // Without circles, the same points come at once.
    show(points("places"))
    val alone = next.sources.singleOrNull() as GeoJsonSource?
    check(alone != null && !alone.options.cluster && ids(alone) == listOf("a", "b", "c")) { "another grouping reads the file again" }

    // A file that arrives after the end does nothing.
    show("$places,${points("bad")}")
    map.destroy()
    arrive()
    check(quiet()) { "the map did something after its end" }
    println("passed")
}

private fun color(argb: Int) = org.maplibre.android.utils.ColorUtils.colorToRgbaString(argb)
