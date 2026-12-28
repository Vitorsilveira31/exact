package org.maplibre.android.maps

import android.content.Context
import android.graphics.Bitmap
import android.graphics.PointF
import android.graphics.RectF
import android.os.Bundle
import android.os.Handler
import android.view.MotionEvent
import android.widget.FrameLayout
import kotlin.math.PI
import kotlin.math.ln
import kotlin.math.pow
import kotlin.math.tan
import org.maplibre.android.MapLibre
import org.maplibre.android.camera.CameraPosition
import org.maplibre.android.camera.CameraUpdate
import org.maplibre.android.geometry.LatLng
import org.maplibre.android.style.layers.Layer
import org.maplibre.android.style.sources.Source
import org.maplibre.geojson.Feature
import org.maplibre.geojson.Point

class MapLibreMapOptions {
    companion object { fun createFromAttributes(context: Context) = MapLibreMapOptions() }

    lateinit var start: CameraPosition
    var texture = false
    var cover = 0
    fun textureMode(on: Boolean) = apply { texture = on }
    fun foregroundLoadColor(color: Int) = apply { cover = color }
    fun camera(position: CameraPosition) = apply { start = position }
}

/** Keeps the order of its calls, which the library asks for. */
class MapView(context: Context, val options: MapLibreMapOptions) : FrameLayout(context) {
    companion object { val all = mutableListOf<MapView>() }

    val calls = mutableListOf<String>()
    val map = MapLibreMap(this)
    val moves = mutableListOf<() -> Unit>()
    val touches = mutableListOf<Int>()
    val failures = mutableListOf<OnDidFailLoadingMapListener>()
    val styles = mutableListOf<OnDidFinishLoadingStyleListener>()
    var ready: OnMapReadyCallback? = null

    fun interface OnCameraIsChangingListener { fun onCameraIsChanging() }
    fun interface OnCameraDidChangeListener { fun onCameraDidChange(animated: Boolean) }
    fun interface OnDidFailLoadingMapListener { fun onDidFailLoadingMap(message: String?) }
    fun interface OnDidFinishLoadingStyleListener { fun onDidFinishLoadingStyle() }
    fun interface OnStyleImageMissingListener { fun onStyleImageMissing(id: String) }

    val missing = mutableListOf<OnStyleImageMissingListener>()
    fun addOnStyleImageMissingListener(listener: OnStyleImageMissingListener) { missing += listener }

    init {
        check(MapLibre.ready) { "the library was not opened" }
        all.add(this)
    }

    override fun onTouchEvent(event: MotionEvent) = touches.add(event.action)
    fun onCreate(state: Bundle?) { calls += "create" }
    fun onStart() { calls += "start" }
    fun onResume() { calls += "resume" }
    fun onPause() { calls += "pause" }
    fun onStop() { calls += "stop" }
    fun onDestroy() { calls += "destroy" }
    fun getMapAsync(callback: OnMapReadyCallback) { ready = callback }
    fun addOnCameraIsChangingListener(listener: OnCameraIsChangingListener) { moves += listener::onCameraIsChanging }
    fun addOnCameraDidChangeListener(listener: OnCameraDidChangeListener) { moves += { listener.onCameraDidChange(false) } }
    fun addOnDidFailLoadingMapListener(listener: OnDidFailLoadingMapListener) { failures += listener }
    fun addOnDidFinishLoadingStyleListener(listener: OnDidFinishLoadingStyleListener) { styles += listener }

    fun load(style: Style) {
        map.style = style
        styles.forEach { it.onDidFinishLoadingStyle() }
    }
}

fun interface OnMapReadyCallback { fun onMapReady(map: MapLibreMap) }

class UiSettings {
    var isRotateGesturesEnabled = true
    var isTiltGesturesEnabled = true
    var isCompassEnabled = true
    var logo = listOf(8, 8, 8, 8)
    var attribution = listOf(184, 8, 8, 8)
    val logoMarginLeft get() = logo[0]
    val logoMarginTop get() = logo[1]
    val logoMarginRight get() = logo[2]
    val logoMarginBottom get() = logo[3]
    val attributionMarginLeft get() = attribution[0]
    val attributionMarginTop get() = attribution[1]
    val attributionMarginRight get() = attribution[2]
    val attributionMarginBottom get() = attribution[3]
    fun setLogoMargins(left: Int, top: Int, right: Int, bottom: Int) { logo = listOf(left, top, right, bottom) }
    fun setAttributionMargins(left: Int, top: Int, right: Int, bottom: Int) { attribution = listOf(left, top, right, bottom) }
}

class MapLibreMap(val view: MapView) {
    fun interface OnCameraIdleListener { fun onCameraIdle() }
    fun interface OnMapClickListener { fun onMapClick(at: LatLng): Boolean }

    /** What the library has drawn, by layer. */
    val rendered = mutableMapOf<String, List<Feature>>()
    val clicks = mutableListOf<OnMapClickListener>()
    fun addOnMapClickListener(listener: OnMapClickListener) { clicks += listener }
    fun queryRenderedFeatures(box: RectF, vararg layers: String) = layers.flatMap { rendered[it].orEmpty() }.filter {
        val at = projection.toScreenLocation((it.geometry() as Point).run { LatLng(latitude(), longitude()) })
        at.x in box.left..box.right && at.y in box.top..box.bottom
    }
    fun animateCamera(update: CameraUpdate) = place(update.getCameraPosition(this)!!)

    val uiSettings = UiSettings()
    val projection = Projection(this)
    val cameraPosition: CameraPosition get() = position ?: view.options.start
    private var position: CameraPosition? = null
    var style: Style? = null
    var styleUrl = ""
    var moved = 0
    private val idle = mutableListOf<OnCameraIdleListener>()

    fun setMinZoomPreference(zoom: Double) = check(zoom == 0.0)
    fun setMaxZoomPreference(zoom: Double) = check(zoom == 22.0)
    fun addOnCameraIdleListener(listener: OnCameraIdleListener) { idle += listener }
    fun setStyle(builder: Style.Builder) { styleUrl = builder.uri }
    fun moveCamera(update: CameraUpdate) {
        moved++
        place(update.getCameraPosition(this)!!)
    }

    /** A gesture ends at a place. */
    fun pan(latitude: Double, longitude: Double, zoom: Double) =
        place(CameraPosition.Builder(cameraPosition).target(LatLng(latitude, longitude)).zoom(zoom).build())

    private fun place(to: CameraPosition) {
        position = to
        view.moves.forEach { it() }
        Handler.later { idle.forEach { it.onCameraIdle() } }
    }
}

/** The middle of the free part of the view shows the target. */
class Projection(private val map: MapLibreMap) {
    fun toScreenLocation(place: LatLng): PointF {
        val at = map.cameraPosition
        val world = 512 * 2.0.pow(at.zoom) * 2
        fun y(latitude: Double) = 0.5 - ln(tan(PI / 4 + latitude * PI / 360)) / (2 * PI)
        val target = at.target!!
        val (left, top, right, bottom) = at.padding!!
        val frame = android.view.Window.root
        return PointF(
            ((place.longitude - target.longitude) / 360 * world + (left + frame.width - right) / 2).toFloat(),
            ((y(place.latitude) - y(target.latitude)) * world + (top + 640 - bottom) / 2).toFloat(),
        )
    }
}

class Style {
    class Builder {
        var uri = ""
        fun fromUri(uri: String) = apply { this.uri = uri }
    }

    val sources = mutableListOf<Source>()
    val layers = mutableListOf<Layer>()
    val images = mutableMapOf<String, Bitmap>()
    /** How often a layer came or left. */
    var changes = 0
    fun addImage(id: String, image: Bitmap) { images[id] = image }
    fun getSource(id: String) = sources.find { it.id == id }
    fun addSource(source: Source) { check(sources.none { it.id == source.id }); sources += source }
    fun addLayer(layer: Layer) {
        check(layers.none { it.id == layer.id } && sources.any { it.id == layer.sourceId })
        check(!layer.added) { "a layer went into two styles" }
        layer.added = true
        layers += layer
        changes++
    }
    fun removeLayer(layer: Layer) = layers.remove(layer).also { check(it); layer.added = false; changes++ }
    fun removeSource(source: Source): Boolean {
        check(layers.none { it.sourceId == source.id }) { "a layer still uses the source" }
        return sources.remove(source).also { check(it) }
    }
}
