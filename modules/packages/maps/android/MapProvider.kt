package exact.modules.exact_maps

import android.app.ActivityManager
import android.content.Context
import android.content.res.Configuration
import android.graphics.Insets
import android.os.Build
import android.os.SystemClock
import android.view.MotionEvent
import android.view.ViewTreeObserver
import android.view.WindowInsets
import android.widget.FrameLayout
import exact.android.ExactModule
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import exact.android.ExactNativeFactory
import exact.android.ExactNativeInstance
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.atan
import kotlin.math.floor
import kotlin.math.ln
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow
import kotlin.math.sinh
import kotlin.math.tan
import org.json.JSONObject
import org.maplibre.android.MapLibre
import org.maplibre.android.camera.CameraPosition
import org.maplibre.android.camera.CameraUpdateFactory
import org.maplibre.android.geometry.LatLng
import org.maplibre.android.maps.MapLibreMap
import org.maplibre.android.maps.MapLibreMapOptions
import org.maplibre.android.maps.MapView
import org.maplibre.android.maps.Style

fun exactModule(context: ExactModuleContext): ExactModule = object : ExactModule(context) {
    override val views = mapOf("Map" to ExactNativeFactory { module, props, events ->
        MapSurface(module.androidContext, events).apply { setProps(props) }
    })
}

internal data class Place(val latitude: Double, val longitude: Double) {
    val valid get() = latitude in -90.0..90.0 && longitude in -180.0..180.0
    val point get() = LatLng(latitude, longitude)

    fun json(): JSONObject = JSONObject().put("latitude", latitude).put("longitude", longitude)
}

internal fun placeOf(json: JSONObject) = Place(json.optDouble("latitude"), json.optDouble("longitude"))

internal data class Camera(val center: Place, val zoom: Double)

internal data class Region(
    val camera: Camera, val north: Double, val south: Double, val east: Double, val west: Double,
) {
    fun json(): JSONObject = JSONObject().put("center", camera.center.json()).put("zoom", camera.zoom)
        .put("bounds", JSONObject().put("north", north).put("south", south).put("east", east).put("west", west))
}

private fun wrapped(longitude: Double) = longitude - 360 * floor((longitude + 180) / 360)

/** What a view of [width] by [height] logical pixels shows. At zoom 0 the world is 512 of them wide. */
internal fun region(camera: Camera, width: Double, height: Double): Region {
    val world = 512 * 2.0.pow(camera.zoom)
    val (latitude, longitude) = camera.center
    val middle = 0.5 - ln(tan(PI / 4 + latitude * PI / 360)) / (2 * PI)
    fun latitudeAt(y: Double) = atan(sinh(PI * (1 - 2 * y.coerceIn(0.0, 1.0)))) * 180 / PI
    val full = width >= world
    val half = width / world * 180
    val east = wrapped(longitude + half)
    return Region(
        camera, latitudeAt(middle - height / world / 2), latitudeAt(middle + height / world / 2),
        if (full || east == -180.0) 180.0 else east, if (full) -180.0 else wrapped(longitude - half),
    )
}

/** Follows the camera of the app and reports where the map comes to rest. */
internal open class MapCamera(protected val context: Context, events: ExactNativeEvents) : ExactNativeInstance(events) {
    final override val view = Frame(context, this)
    protected val density = context.resources.displayMetrics.density
    /** The library's view. It has its own thread for drawing. Everything else is on the main thread. */
    private var surface: MapView? = null
    /** Null until the library has a surface to draw on. */
    protected var map: MapLibreMap? = null
        private set
    /** The margins of the logo and the attribution button in a map without insets. */
    private var margins = emptyList<Int>()
    private var requested: Camera? = null
    private var last: Region? = null
    private val echoes = ArrayDeque<Pair<Camera, Long>>()
    private var pending = false
    private var padding = 0.0
    private var placed: Pair<Insets, Pair<Int, Int>>? = null
    private var unstyled = false
    /** Without OpenGL ES 3 the library throws on its thread for drawing, which ends the app. */
    private val supported by lazy {
        val version = context.getSystemService(ActivityManager::class.java).deviceConfigurationInfo.reqGlEsVersion
        (version >= 0x30000).also {
            if (!it) events.event("unavailable", "The map needs OpenGL ES 3, which this device does not have")
        }
    }
    private var shown = false

    /** Reads and checks what stands on the map. Returns the step that draws it. */
    protected open fun layers(props: Map<String, String>): () -> Unit = {}

    /** The camera moved, or the library is ready. */
    protected open fun moved() {}

    /** The library can draw lines and areas. */
    protected open fun styled(style: Style) {}

    /** Whether the event presses a marker. */
    open fun touched(event: MotionEvent) = false

    final override fun setProps(props: Map<String, String>) {
        val center: Place
        val zoom: Double
        val bottom: Double
        val draw: () -> Unit
        try {
            center = placeOf(JSONObject(props.getValue("center")))
            require(center.valid) { "Use degrees within latitude ±90 and longitude ±180." }
            zoom = props["zoom"]?.toDoubleOrNull() ?: Double.NaN
            require(zoom.isFinite()) { "Use a finite zoom." }
            bottom = props["cameraPaddingBottom"]?.toDoubleOrNull() ?: 0.0
            require(bottom.isFinite() && bottom >= 0) { "Set cameraPaddingBottom to a nonnegative distance in CSS pixels." }
            draw = layers(props)
        } catch (error: IllegalArgumentException) {
            // Throwing retires the view. Only the first mount has no valid map to keep.
            if (requested == null) throw error
            events.event("unavailable", error.message)
            return
        }
        aim(Camera(center, zoom.coerceIn(0.0, 22.0)), bottom)
        draw()
    }

    private fun aim(camera: Camera, bottom: Double) {
        if (requested != camera) {
            val current = last?.camera == camera
            // A padding change may carry the displayed region while a new camera waits for layout.
            if (!(pending && current && padding != bottom)) {
                requested = camera
                val now = SystemClock.uptimeMillis()
                val echo = echoes.indexOfFirst { (at, time) -> at == camera && now - time < 1000 }
                if (echo >= 0) repeat(echo + 1) { echoes.removeFirst() } else echoes.clear()
                pending = echo < 0 && !current
            }
        } else if (padding == bottom) return
        padding = bottom
        place()
    }

    /** Fits the camera into the part of the view that nothing covers. */
    fun place() {
        val camera = requested ?: return
        val size = view.width to view.height
        if (size.first == 0 || size.second == 0) return
        if (surface == null && supported) open(camera)
        val map = map ?: return
        val safe = view.safe()
        val free = size.second - safe.top - safe.bottom
        val bottom = min((padding * density).toInt(), max(0, free - 1))
        val insets = Insets.of(safe.left, safe.top, safe.right, safe.bottom + bottom)
        val width = size.first - insets.left - insets.right
        val height = free - bottom
        if (width <= 0 || height <= 0 || !pending && placed == insets to size) return
        // Keep a pan, even when the app has not sent its new coordinates back.
        val (center, zoom) = last?.camera?.takeIf { !pending } ?: camera
        placed = insets to size
        pending = false
        map.uiSettings.run {
            val (left, top, right, below) = margins
            setLogoMargins(left + insets.left, top + insets.top, right + insets.right, below + insets.bottom)
            val (left2, top2, right2, below2) = margins.drop(4)
            setAttributionMargins(left2 + insets.left, top2 + insets.top, right2 + insets.right, below2 + insets.bottom)
        }
        map.moveCamera(CameraUpdateFactory.newCameraPosition(
            CameraPosition.Builder().target(center.point).zoom(zoom).bearing(0.0).tilt(0.0)
                .padding(insets.left.toDouble(), insets.top.toDouble(), insets.right.toDouble(), insets.bottom.toDouble())
                .build()))
        // A resize can change the bounds and leave the camera as it is.
        report(gesture = false)
        moved()
    }

    private fun report(gesture: Boolean) {
        val (insets, size) = placed ?: return
        val at = map?.cameraPosition ?: return
        val center = at.target ?: return
        val longitude = center.longitude
        val camera = Camera(Place(center.latitude, if (abs(longitude) > 180) wrapped(longitude) else longitude), at.zoom.coerceIn(0.0, 22.0))
        val region = region(
            camera,
            (size.first - insets.left - insets.right) / density.toDouble(),
            (size.second - insets.top - insets.bottom) / density.toDouble(),
        )
        if (region == last) return
        events.event("onregionchange", region.json())
        if (gesture && requested != camera) {
            val now = SystemClock.uptimeMillis()
            echoes.removeAll { (_, time) -> now - time >= 1000 }
            echoes.add(camera to now)
        }
        last = region
    }

    private fun open(camera: Camera) {
        MapLibre.getInstance(context)
        // The texture is black until the style is there. The page's default color covers it, since nothing is behind it.
        val mode = context.resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK
        val cover = if (mode == Configuration.UI_MODE_NIGHT_YES) 0xff0f172a else 0xfff8fafc
        // A texture, unlike a surface, takes the clip, opacity and place of the view.
        val options = MapLibreMapOptions.createFromAttributes(context).textureMode(true)
            .foregroundLoadColor(cover.toInt())
            .camera(CameraPosition.Builder().target(camera.center.point).zoom(camera.zoom).build())
        val surface = MapView(context, options).also { this.surface = it }
        surface.onCreate(null)
        view.addView(surface, 0, FrameLayout.LayoutParams(FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT))
        surface.addOnCameraIsChangingListener { moved() }
        surface.addOnCameraDidChangeListener { moved() }
        surface.addOnDidFailLoadingMapListener { unstyled() }
        // The library tries again after a failure, and then calls only this listener.
        surface.addOnDidFinishLoadingStyleListener { map?.style?.let(::styled) }
        surface.getMapAsync(::ready)
        if (shown) start(surface)
    }

    private fun unstyled() {
        if (!unstyled && map?.style == null) {
            unstyled = true
            events.event("unavailable", "Check the map style URL and access to its resources")
        }
    }

    private fun ready(map: MapLibreMap) {
        // The view can leave before the library is ready.
        if (surface == null) return
        this.map = map
        map.setMinZoomPreference(0.0)
        map.setMaxZoomPreference(22.0)
        map.uiSettings.run {
            isRotateGesturesEnabled = false
            isTiltGesturesEnabled = false
            isCompassEnabled = false
            margins = listOf(
                logoMarginLeft, logoMarginTop, logoMarginRight, logoMarginBottom,
                attributionMarginLeft, attributionMarginTop, attributionMarginRight, attributionMarginBottom,
            )
        }
        map.addOnCameraIdleListener { if (!pending) report(gesture = true) }
        pending = true
        place()
        map.setStyle(Style.Builder().fromUri(STYLE))
        // While the device is offline, the library looks into its cache and reports no failure.
        view.postDelayed({ if (this.map === map && !MapLibre.isConnected()) unstyled() }, 3000)
    }

    private fun start(surface: MapView) {
        surface.onStart()
        surface.onResume()
    }

    /** Stops drawing and loading while nobody can see the map. */
    fun show(shown: Boolean) {
        if (this.shown == shown) return
        this.shown = shown
        val surface = surface ?: return
        if (shown) return start(surface)
        surface.onPause()
        surface.onStop()
    }

    /** Frees the surface, its thread and the native map. The library wants all of its calls on the main thread. */
    override fun destroy() {
        show(false)
        requested = null
        map = null
        surface?.onDestroy()
        surface = null
        view.removeAllViews()
    }
}

/** The box of the map, with the view of the library at the back. */
internal class Frame(context: Context, private val owner: MapCamera) :
    FrameLayout(context), ViewTreeObserver.OnPreDrawListener {
    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        viewTreeObserver.addOnPreDrawListener(this)
    }

    override fun onDetachedFromWindow() {
        viewTreeObserver.removeOnPreDrawListener(this)
        super.onDetachedFromWindow()
    }

    /** The bars can cover another part of the view after a layout, a scroll or a change of the window. */
    override fun onPreDraw(): Boolean {
        owner.place()
        return true
    }

    override fun onVisibilityAggregated(visible: Boolean) {
        super.onVisibilityAggregated(visible)
        owner.show(visible)
    }

    override fun dispatchTouchEvent(event: MotionEvent): Boolean {
        // A finger that starts on the map moves the map, not the page around it.
        if (event.actionMasked == MotionEvent.ACTION_DOWN) parent?.requestDisallowInterceptTouchEvent(true)
        val action = event.action
        // The map had the start of the touch, which can become a pan. A press takes it back.
        if (owner.touched(event)) event.action = MotionEvent.ACTION_CANCEL
        return super.dispatchTouchEvent(event).also { event.action = action }
    }

    /** How far the system's bars and the display's cutout reach over each edge of the view. */
    fun safe(): Insets {
        val insets = rootWindowInsets ?: return Insets.NONE
        val bars = if (Build.VERSION.SDK_INT >= 30) {
            insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout())
        } else {
            stable(insets)
        }
        val at = IntArray(2).also(::getLocationInWindow)
        // An edge past the window by more than its rounding is on no bar.
        fun covered(inside: Int, bar: Int) = if (inside < -1) 0 else max(0, bar - max(0, inside))
        return Insets.of(
            covered(at[0], bars.left), covered(at[1], bars.top),
            covered(rootView.width - at[0] - width, bars.right), covered(rootView.height - at[1] - height, bars.bottom),
        )
    }

    @Suppress("DEPRECATION")
    private fun stable(insets: WindowInsets): Insets {
        val cutout = insets.displayCutout
        val cut = if (cutout == null) Insets.NONE else {
            Insets.of(cutout.safeInsetLeft, cutout.safeInsetTop, cutout.safeInsetRight, cutout.safeInsetBottom)
        }
        return Insets.max(insets.stableInsets, cut)
    }
}
