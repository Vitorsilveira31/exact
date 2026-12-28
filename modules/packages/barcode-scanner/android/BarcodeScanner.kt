package exact.modules.exact_barcode_scanner

import android.Manifest
import android.app.Activity
import android.app.Application
import android.content.Context
import android.content.pm.PackageManager
import android.graphics.Matrix
import android.graphics.SurfaceTexture
import android.os.Bundle
import android.os.Handler
import android.os.HandlerThread
import android.os.SystemClock
import android.util.Size
import android.view.TextureView
import exact.android.ExactModule
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import exact.android.ExactNativeFactory
import exact.android.ExactNativeInstance
import kotlin.math.max
import org.json.JSONArray
import org.json.JSONObject

fun exactModule(context: ExactModuleContext): ExactModule = object : ExactModule(context) {
    override val views = mapOf("barcode-scanner" to ExactNativeFactory { module, props, events ->
        Scanner(module.androidContext as Activity, events).apply { setProps(props) }
    })
}

/** What one run of the camera tells the view, on the camera's thread. */
internal interface Viewer {
    /**
     * The camera sends pictures of [size], which stand upright after [turn] degrees clockwise. The
     * system shows those of a front camera as a mirror does.
     */
    fun opened(size: Size, turn: Int, mirrored: Boolean)

    /** The codes in an upright picture of [width] by [height] pixels. */
    fun read(codes: List<Sighting>, width: Int, height: Int)

    fun failed(reason: String, message: String)
}

private class Scanner(private val activity: Activity, events: ExactNativeEvents) :
    ExactNativeInstance(events), Application.ActivityLifecycleCallbacks {
    override val view = Picture(activity, ::sync)
    private val sightings = Sightings()
    private val worker = lazy { HandlerThread("exact.barcode-scanner").apply { start() } }
    private var formats = FORMATS.toSet()
    private var active = false
    private var facing = "environment"
    private var torch = false
    /** The direction that was asked for, or null. */
    private var running: String? = null
    private var asked = false
    /** Whether the system still asks. */
    private var asking = false
    private var camera: ScannerCamera? = null
    /** Tells the answers of this camera from those of an earlier one. */
    private var run: Run? = null

    override fun setProps(props: Map<String, String>) {
        active = props["active"] != "false"
        facing = props["facing"] ?: "environment"
        torch = props["torch"] == "true"
        formats = props["formats"]?.let(::JSONArray)?.run { List(length(), ::getString).toSet() } ?: FORMATS.toSet()
        // Each activation asks for the camera at most once.
        if (!active) asked = false
        camera?.set(formats, torch)
        sync()
    }

    override fun destroy() {
        active = false
        sync()
        activity.unregisterActivityLifecycleCallbacks(this)
        if (worker.isInitialized()) worker.value.quitSafely()
    }

    private fun sync() {
        val wanted = facing.takeIf { active && view.shown && view.texture != null }
        if (wanted == running) return
        running = wanted
        // Many phones open one camera at a time.
        camera?.close()
        camera = null
        run = null
        view.source = null
        if (wanted != null) start(wanted)
    }

    private fun start(facing: String) {
        sightings.forget()
        if (activity.checkSelfPermission(Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED) return open(facing)
        if (asking) return
        if (asked) return refuse("denied", "Allow the camera for this app in Settings to scan a code.")
        if (!view.hasWindowFocus()) {
            // The view calls again with the focus. Another question can be open until then.
            running = null
            return
        }
        asked = true
        asking = true
        activity.registerActivityLifecycleCallbacks(this)
        activity.requestPermissions(arrayOf(Manifest.permission.CAMERA), 0)
    }

    /** The system asks in an activity of its own, so the answer is there when the app's activity resumes. */
    override fun onActivityResumed(resumed: Activity) {
        if (resumed !== activity) return
        activity.unregisterActivityLifecycleCallbacks(this)
        asking = false
        // An answer counts for the activation that waits for it.
        asked = active
        if (camera == null) running?.let(::start)
    }

    private fun open(facing: String) {
        val viewer = Run().also { run = it }
        camera = ScannerCamera(activity, Handler(worker.value.looper), checkNotNull(view.texture), viewer).also {
            view.turned = { rotation -> it.rotation = rotation }
            it.rotation = view.rotationNow()
            it.set(formats, torch)
            it.open(facing)
        }
    }

    private fun refuse(reason: String, message: String) =
        events.event("unavailable", JSONObject().put("reason", reason).put("message", message))

    private inner class Run : Viewer {
        private var mirrored = false

        private fun post(work: () -> Unit) = activity.mainExecutor.execute { if (run === this) work() }

        override fun opened(size: Size, turn: Int, mirrored: Boolean) = post {
            this.mirrored = mirrored
            view.source = if (turn % 180 == 0) size else Size(size.height, size.width)
        }

        override fun read(codes: List<Sighting>, width: Int, height: Int) = post {
            val scale = max(view.width.toFloat() / width, view.height.toFloat() / height)
            val pixel = activity.resources.displayMetrics.density.toDouble()
            // The picture fills the view from the middle.
            fun x(at: Float) = ((at - width / 2f) * (if (mirrored) -scale else scale) + view.width / 2f) / pixel
            fun y(at: Float) = ((at - height / 2f) * scale + view.height / 2f) / pixel
            val shown = codes.filter { code ->
                val middle = code.corners.sumOf { x(it.x) } / 4 to code.corners.sumOf { y(it.y) } / 4
                code.format in formats && middle.first in 0.0..<view.width / pixel && middle.second in 0.0..<view.height / pixel
            }
            for (code in sightings.arrivals(shown, SystemClock.uptimeMillis())) {
                // In a mirror the top right corner of an upright code is at the top left.
                val corners = (if (mirrored) listOf(1, 0, 3, 2) else listOf(0, 1, 2, 3)).map { code.corners[it].run { x(x) to y(y) } }
                val left = corners.minOf { it.first }
                val top = corners.minOf { it.second }
                events.event("detect", JSONObject()
                    .put("rawValue", code.value).put("format", code.format)
                    .put("boundingBox", JSONObject().put("x", left).put("y", top)
                        .put("width", corners.maxOf { it.first } - left).put("height", corners.maxOf { it.second } - top))
                    .put("cornerPoints", JSONArray(corners.map { (x, y) -> JSONObject().put("x", x).put("y", y) })))
            }
        }

        override fun failed(reason: String, message: String) = post { refuse(reason, message) }
    }

    override fun onActivityCreated(created: Activity, state: Bundle?) {}
    override fun onActivityStarted(started: Activity) {}
    override fun onActivityPaused(paused: Activity) {}
    override fun onActivityStopped(stopped: Activity) {}
    override fun onActivitySaveInstanceState(saved: Activity, state: Bundle) {}
    override fun onActivityDestroyed(destroyed: Activity) {}
}

/** Shows the camera. A texture, unlike a surface, takes the clip, opacity and place of the view. */
private class Picture(context: Context, private val changed: () -> Unit) :
    TextureView(context), TextureView.SurfaceTextureListener {
    /** Whether a person can see the view: it is in a window that is shown, and nothing hides it. */
    var shown = false
        private set
    var texture: SurfaceTexture? = null
        private set
    var turned: (Int) -> Unit = {}
    /** The size of the picture when the device stands in its natural orientation. */
    var source: Size? = null
        set(value) {
            field = value
            place()
        }
    private var rotation = 0

    init {
        surfaceTextureListener = this
        isOpaque = false
    }

    fun rotationNow() = display?.rotation?.times(90) ?: 0

    override fun onVisibilityAggregated(visible: Boolean) {
        super.onVisibilityAggregated(visible)
        shown = visible
        changed()
    }

    override fun onWindowFocusChanged(focused: Boolean) {
        super.onWindowFocusChanged(focused)
        if (focused) changed()
    }

    override fun onSurfaceTextureAvailable(new: SurfaceTexture, width: Int, height: Int) {
        texture = new
        changed()
    }

    override fun onSurfaceTextureSizeChanged(same: SurfaceTexture, width: Int, height: Int) = place()

    override fun onSurfaceTextureDestroyed(old: SurfaceTexture): Boolean {
        texture = null
        changed()
        return true
    }

    override fun onSurfaceTextureUpdated(same: SurfaceTexture) {
        // A turn by 180 degrees changes no size.
        if (rotationNow() != rotation) place()
    }

    /** The view stretches the picture to its box. This gives it back its shape, stands it upright and fills the box. */
    private fun place() {
        rotation = rotationNow()
        turned(rotation)
        val size = source ?: return
        val x = width / 2f
        val y = height / 2f
        val (across, down) = if (rotation % 180 == 0) size.width to size.height else size.height to size.width
        val scale = max(width.toFloat() / across, height.toFloat() / down)
        setTransform(Matrix().apply {
            setScale(size.width.toFloat() / width, size.height.toFloat() / height, x, y)
            postRotate(-rotation.toFloat(), x, y)
            postScale(scale, scale, x, y)
        })
    }
}
