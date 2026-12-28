package exact.android

import android.graphics.Canvas
import android.graphics.RenderNode
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import android.view.Choreographer
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.EdgeEffect
import kotlin.math.exp

/** How long nothing but the renderer has to draw the page before whole frames show it again. */
private const val CALM_MS = 100L
/** For how many frames after the last one that was drawn the next is waited for. */
private const val LINGERS = 3
/** How far a refresh can be from where Android expected it. The refresh before is further. */
private const val EARLY_NS = 2_000_000L

/**
 * The view beneath the canvas of a page. The renderer draws the page into it as whole frames, which go to the screen past
 * the window (LLP 1172.023.007 D17). While they do, the canvas draws nothing and the window has no frames.
 */
internal class UniformScreen(private val host: ExactCanvasView) : SurfaceHolder.Callback {
    private val view = SurfaceView(host.context)
    /** Whether the surface is there and has the size of the canvas. */
    private var ready = false
    /** Whether whole frames show the page. */
    var shows = false
        private set
    /** What the host draws for a whole frame goes nowhere: a page that shows one has nothing that the host draws. */
    private val nowhere = Canvas()
    private val nothing = RenderNode("edges")
    /** Until when the canvas draws the page itself. */
    private var until = 0L

    private val clock = Choreographer.getInstance()
    // A message that waits for no layout, as the window can have asked for one.
    private val main = Handler.createAsync(Looper.getMainLooper())
    /** Whether a frame is asked for, whether the next refresh calls [refresh], and for how many it did nothing. */
    private var asked = false
    private var waits = false
    private var idle = 0
    /** Animations and touches of a refresh are done once its message is, so a frame shows them all. */
    private val end = Runnable {
        if (asked) {
            asked = false
            idle = 0
            if (shows) host.draws(nowhere)
        }
        if (shows && idle++ < LINGERS) await()
    }
    /** From when a frame of this refresh is to show, on the clock of [System.nanoTime]. */
    var due = 1L
        private set
    private val refresh = Choreographer.FrameCallback { refreshes() }
    // From Android 13 on. A frame that shows as soon as it is done would take the place of the one before, when that is late.
    private val timed = if (Build.VERSION.SDK_INT < 33) null else Choreographer.VsyncCallback {
        val shows = it.preferredFrameTimeline.expectedPresentationTimeNanos
        due = shows - EARLY_NS
        refreshes()
    }
    private val again = Runnable { if (!shows) host.redraw() }

    private fun refreshes() {
        waits = false
        main.postAtFrontOfQueue(end)
    }

    /** The page's surface, or null when that is gone, for the renderer. */
    var take: (SurfaceHolder?) -> Unit = {}

    fun open(parent: ViewGroup) {
        view.importantForAccessibility = View.IMPORTANT_FOR_ACCESSIBILITY_NO
        view.holder.addCallback(this)
        parent.addView(view, 0, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
    }

    override fun surfaceCreated(holder: SurfaceHolder) = Unit

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        leave()
        until = 0
        take(holder)
        ready = width == host.width && height == host.height
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        leave()
        ready = false
        take(null)
    }

    /** Whether what the host draws on `canvas` is to be a whole frame. */
    fun takes(canvas: Canvas): Boolean {
        if (shows) return canvas === nowhere
        if (!ready || !canvas.isHardwareAccelerated || canvas.isSharePicture || host.recordsPage) return false
        if (host.scene.revision == 0L) return false
        val now = SystemClock.uptimeMillis()
        if (!isPlain()) {
            until = now + CALM_MS
            return false
        }
        if (now < until) {
            main.removeCallbacks(again)
            main.postDelayed(again, until - now)
        }
        return now >= until
    }

    /** Whether the window has nothing to draw on `canvas`, because a whole frame shows the page. */
    fun covers(canvas: Canvas) = shows && canvas !== nowhere && canvas.isHardwareAccelerated && !host.recordsPage

    /** The window system has a whole frame, before the window's next one. */
    fun show() {
        shows = true
    }

    /** Has the canvas draw the page from its next frame on. */
    fun leave() {
        until = SystemClock.uptimeMillis() + CALM_MS
        if (!shows) return
        shows = false
        asked = false
        host.redraw()
    }

    /** Asks for a frame at the end of this refresh of the screen, or of the next one. */
    fun request() {
        if (!isPlain()) return leave()
        asked = true
        await()
    }

    private fun await() {
        if (waits) return
        waits = true
        if (timed == null) clock.postFrameCallback(refresh) else clock.postVsyncCallback(timed)
    }

    /** Whether the renderer can draw all that the page shows. It cannot stretch or fade what the host does. */
    private fun isPlain(): Boolean {
        val scene = host.scene
        return (!host.edges.active || host.edges.stretches(host.activeScrollId)) &&
            host.gestures.hiddenReorderRowId == 0 &&
            !(ExactPredictiveBack.ENABLED && host.predictiveBack?.isActive == true) &&
            !(EXIT_MOTION && scene.exits.running) &&
            !(SHARED_ELEMENTS && scene.shared.flying) &&
            !(TEXT_SELECTION && scene.isSelecting) &&
            !(PULL_REFRESH && scene.refreshes) &&
            !(EXACT_BACKDROP_BLUR_ENABLED && scene.backdrops.any) &&
            !(NATIVE_CONTROLS && (scene.controls?.childCount ?: 0) > 0) &&
            !isSecure() &&
            scene.editableIds.none { shows(scene, it) }
    }

    /** Whether pictures of the screen leave the window out. That is not said to hold for the layers in it. */
    private fun isSecure() = (host.rootView.layoutParams as? WindowManager.LayoutParams)
        ?.let { it.flags and WindowManager.LayoutParams.FLAG_SECURE != 0 } == true

    /** How much the edge effects of the page add to the scale of the scroller that is pulled past its end. */
    var pulledX = 0f
        private set
    var pulledY = 0f
        private set

    /** Moves the stretch of a scroller on as the platform does, which it only does for a recording. */
    fun pull(id: Int) {
        val node = host.scene.nodeById(id) ?: return
        val density = host.resources.displayMetrics.density
        val edges = host.edges
        val recording = nothing.beginRecording()
        val more = edges.drawEdges(recording, node.shownWidth * density, node.shownHeight * density)
        nothing.endRecording()
        pulledX = stretch(edges.left) - stretch(edges.right)
        pulledY = stretch(edges.top) - stretch(edges.bottom)
        if (more) host.postInvalidateOnAnimation()
    }

    /**
     * What `EdgeEffect` tells its canvas for a distance:
     * https://android.googlesource.com/platform/frameworks/base/+/refs/heads/android16-release/core/java/android/widget/EdgeEffect.java
     */
    private fun stretch(edge: EdgeEffect): Float {
        val distance = edge.distance.coerceIn(0f, 1f)
        return 0.016f * distance + (0.016 * (1 - exp(-distance * Math.E / 0.33f))).toFloat()
    }

    /** Whether a box is on a page that shows. */
    private fun shows(scene: SceneState, id: Int): Boolean {
        var node = scene.nodeById(id) ?: return false
        repeat(MAX_SCENE_DEPTH) {
            if (node.isCovered || node.isDialogRoot) return false
            node = scene.nodeById(node.parentId) ?: return true
        }
        return true
    }
}
