package exact.android

import android.content.Context
import android.graphics.Canvas
import android.graphics.Outline
import android.graphics.Path
import android.graphics.Rect
import android.graphics.drawable.GradientDrawable
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.ViewOutlineProvider
import android.view.ViewTreeObserver
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.Button
import android.widget.FrameLayout
import java.util.IdentityHashMap
import kotlin.math.roundToInt

/** How far rounding can put an edge from the side of a box that it lies on, in dp. */
private const val EDGE_DP = 1e-3f

private val OUTSIDE = object : ViewOutlineProvider() {
    override fun getOutline(view: View, outline: Outline) = outline.setRect(-2, -2, -1, -1)
}

/**
 * The canvas clears its ground along with the page where a native view shows through. Put the
 * same colour below the entire stack so a transparent pixel can still show a lower view.
 */
internal class NativeGround(private val root: FrameLayout, private val page: ExactCanvasView) :
    ViewTreeObserver.OnPreDrawListener {
    // Padding the safe area gives the root its own background. A plain setBackgroundColor
    // would let the insets code recolour our drawable in place and lose track of who owns it.
    private val fill = GradientDrawable()
    private var color = 0

    init {
        root.viewTreeObserver.addOnPreDrawListener(this)
    }

    override fun onPreDraw(): Boolean {
        val next = page.primitives.themeState.surfaceArgb(page.isDarkMode)
        if (next != color) {
            fill.setColor(next)
            color = next
        }
        if (root.background == null) root.background = fill
        return true
    }

    fun detach() {
        root.viewTreeObserver.removeOnPreDrawListener(this)
        if (root.background === fill) root.background = null
    }
}

// ViewRootImpl draws the focus outline of a real view using its ancestors' layout
// bounds. A canvas clip or a smaller AccessibilityNodeInfo alone leaves the outline
// at full size. Keep the same parent while scrolling so a SurfaceView stays mounted.
internal class NativeViewport(val container: ExactNativeContainer) : FrameLayout(container.context) {
    init {
        importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
        addView(container, LayoutParams(1, 1))
    }

    /**
     * Whether a stretched scroller draws the view with its rows, so that it does not show behind the
     * canvas too. An outline beside the box hides it in the same frame, and leaves the view visible to
     * accessibility services.
     */
    var inRow = false
        set(value) {
            if (field == value) return
            field = value
            outlineProvider = if (value) OUTSIDE else ViewOutlineProvider.BACKGROUND
            clipToOutline = value
        }

    fun place(x: Int, y: Int, width: Int, height: Int, clip: Rect?) {
        val dx = clip?.left ?: 0
        val dy = clip?.top ?: 0
        placeInParent(x + dx, y + dy, clip?.width() ?: width, clip?.height() ?: height)
        container.placeInParent(-dx, -dy, width, height)
    }

    private fun View.placeInParent(x: Int, y: Int, width: Int, height: Int) {
        val params = layoutParams as LayoutParams
        val origin = Gravity.LEFT or Gravity.TOP
        if (params.gravity == origin && params.leftMargin == x && params.topMargin == y &&
            params.width == width && params.height == height
        ) return
        params.gravity = origin
        params.leftMargin = x
        params.topMargin = y
        params.width = width
        params.height = height
        layoutParams = params
    }
}

// Keep identities, never references to pooled nodes. A newly eligible ancestor
// cannot inherit a pointer that went down before it joined the route.
internal class NativeHandoff(private val scene: SceneState, private val canvas: ExactCanvasView, private val id: Int) {
    private class Mount(node: SceneNode) {
        private val target = HandoffTarget(node)
        val id get() = target.id
        private val horizontal = node.canScrollX
        private val vertical = node.canScrollY

        fun matches(node: SceneNode) =
            target.matches(node) && node.canScrollX == horizontal && node.canScrollY == vertical
    }

    private val canvasOrigin = IntArray(2)
    private val path = ArrayList<Mount>(4)
    private var document = 0
    private var root = 0

    private var revision = 0L
    private var downX = 0f
    private var downY = 0f

    fun cancel() {
        path.clear()
        panHit = null
    }

    private var panHit: CanvasHitResult? = null

    /** `touch-action` closed the drag when it began. As on the canvas, that holds until the finger lifts. */
    private var kept = false

    private fun measure() = hitTestScene(
        scene, root, canvas::restingTransform, downX, downY,
        nativeViewsEnabled = true, hiddenReorderRowId = canvas.hiddenReorderRowId(),
    )

    fun begin(event: MotionEvent) {
        panHit = null
        kept = false
        canvas.getLocationOnScreen(canvasOrigin)
        path.clear()
        document = scene.generation
        root = canvas.renderRootOverride
        var next = id
        while (next != 0 && path.size < MAX_SCENE_DEPTH) {
            val node = scene.nodes[next] ?: break
            if (node.isCovered || node.opacity <= 0f) break
            if (LAYOUT_PANS && panHit == null && (node.motion?.policy ?: 0) and 4 != 0) {
                revision = scene.revision
                downX = (event.rawX - canvasOrigin[0]) / canvas.density
                downY = (event.rawY - canvasOrigin[1]) / canvas.density
                panHit = measure()
                if (panHit?.nativeViewId != id) return cancel()
            }
            path.add(Mount(node))
            if (next == root) return
            if (node.isDialogRoot) break
            if (node.parentId == 0) {
                if (root == 0 && node.id in scene.roots) return
                break
            }
            next = node.parentId
        }
        cancel()
    }

    fun forward(ev: MotionEvent): Boolean {
        // Hit-test the original canvas point even if the sheet moved before handoff.
        if (ev.actionMasked != MotionEvent.ACTION_DOWN) canvas.getLocationOnScreen(canvasOrigin)
        val mapped = MotionEvent.obtain(ev)
        return try {
            mapped.setLocation(ev.rawX - canvasOrigin[0], ev.rawY - canvasOrigin[1])
            if (mapped.actionMasked == MotionEvent.ACTION_DOWN && panHit != null) {
                canvas.handleTouch(mapped, panHit, id)
            } else canvas.dispatchNativeViewHandoffTouch(id, mapped)
        } finally {
            mapped.recycle()
        }
    }

    fun current(): Boolean {
        if (path.isEmpty() || scene.generation != document || canvas.renderRootOverride != root) return false
        var next = id
        for (mount in path) {
            val node = scene.nodes[next] ?: return false
            if (!mount.matches(node) || node.isCovered || node.opacity <= 0f) return false
            if (node.id != root && node.isDialogRoot) return false
            next = if (node.id == root) 0 else node.parentId
        }
        if (next != 0 || root == 0 && path.last().id !in scene.roots) return false
        val down = panHit
        if (LAYOUT_PANS && down != null && revision != scene.revision) {
            val hit = measure()
            if (hit.nativeViewId != id || !hit.keepPanStart(down)) return false
            panHit = hit
            revision = scene.revision
        }
        return true
    }

    fun axes(dx: Float, dy: Float): Int {
        if (!current()) {
            cancel()
            return 0
        }
        if (kept) return 0
        if (LAYOUT_PANS && panHit?.choosePan(scene, root, dx, dy) != null) return HANDOFF_PAN
        val ways = (if (dx < 0f) PAN_RIGHT else PAN_LEFT) or (if (dy < 0f) PAN_DOWN else PAN_UP)
        val axes = scrollableAncestorAxes(scene, id, root, ways, if (horizontalDrag(dx, dy)) SCROLL_MASK_X else SCROLL_MASK_Y)
        kept = axes == HANDOFF_CLOSED
        return if (kept) 0 else axes
    }
}

internal class NativeBinding(
    val nodeId: Int,
    val container: ExactNativeContainer,
    var generation: Int,
) {
    val viewport = NativeViewport(container)
    var commandId: String? = null
        private set
    var commandToken: Any? = null
    var tag: String = ""
    var lastPropsJson: String = ""
    var instance: ExactNativeInstance? = null
        set(value) {
            field = value
            colours = null
        }

    /** What the instance was last told. */
    var colours: NativeColours? = null
    var mountedView: View? = null
    var nonce: Long = 0L
    var shown: NativeViewProjection? = null
    var leftPx: Int = Int.MIN_VALUE
    var topPx: Int = Int.MIN_VALUE
    var widthPx: Int = -1
    var heightPx: Int = -1
    var radiiPx: FloatArray? = null
    var alpha: Float = 1f
    var scale: Float = 1f
    var scaleY: Float = 1f
    var rotation: Float = 0f
    var clipRect: Rect? = null
    var clipQuadPx: FloatArray? = null
    var contentDesc: String = ""
    var testId: String = ""
    var isInert: Boolean = false
    var isDisabled: Boolean = false
    var isPointerNone: Boolean = false
    var isAxHidden: Boolean = false
    var isHidden: Boolean = false
    var prevChildDelegate: View.AccessibilityDelegate? = null
    var installedChildDelegate: View.AccessibilityDelegate? = null
    var installedProxyDelegate: View.AccessibilityDelegate? = null
    var disabledDescendantDelegates: IdentityHashMap<View, Pair<View.AccessibilityDelegate?, View.AccessibilityDelegate>>? = null
    var disabledBypassEnabled: IdentityHashMap<View, Boolean>? = null
    var hasBypassedProvider: Boolean = false
    var disabledProxyActive: Boolean = false
    var savedChildImportantForAx: Int? = null
    var disabledLayoutListener: ViewTreeObserver.OnGlobalLayoutListener? = null
    var canvasPunchExclusions: List<NativeViewProjection.BackdropLayer> = emptyList()

    fun bindCommand(id: String?, fresh: Boolean = false) {
        if (fresh || id != commandId) {
            commandId = id
            commandToken = id?.let { Any() }
        }
    }

    val isOverlay get() = instance is ExactNativeInstance.WindowOverlay

    /** Whether the view lies behind the canvas, which leaves a hole for it. */
    val showsThroughCanvas get() = !isHidden && instance != null && !isOverlay

    /**
     * Move [canvas] from the fractional box of the node to the whole pixels of this view, so that its
     * hole shows neither the window beside the view nor the canvas over it, and cut out the boxes in
     * front. Returns a count to restore, or a negative number without one.
     */
    fun fitHole(canvas: Canvas, density: Float, scratch: BackdropClipOutScratch): Int {
        val box = shown ?: return -1
        val dx = leftPx - box.leftDp * density
        val dy = topPx - box.topDp * density
        val sx = widthPx / (box.widthDp * density)
        val sy = heightPx / (box.heightDp * density)
        val clip = if (box.isUpright()) clipRect else null
        val fits = !box.isUpright() || clip == null && dx == 0f && dy == 0f && sx == 1f && sy == 1f
        val save = if (fits) -1 else canvas.save()
        if (!fits) canvas.translate(dx, dy)
        // A fractional ancestor clip can clear part of a pixel outside the native viewport.
        if (clip != null) {
            canvas.clipRect(clip.left.toFloat(), clip.top.toFloat(), clip.right.toFloat(), clip.bottom.toFloat())
        }
        val clipped = scratch.clipOutAll(canvas, canvasPunchExclusions, density, widthPx.toFloat(), heightPx.toFloat())
        if (fits) return clipped
        canvas.scale(sx, sy)
        return save
    }

    /**
     * Where an edge [at] dp into the layout box falls in the placed view, in pixels. The canvas rounds
     * it in the window. An edge that reaches a side of the box reaches that side of the view.
     */
    private fun edge(at: Float, size: Float, sizePx: Int, origin: Float, originPx: Int, density: Float, upright: Boolean): Int {
        val px = if (upright) ((origin + at) * density).roundToInt() - originPx else (at * density).roundToInt()
        return if (at >= size - EDGE_DP) maxOf(px, sizePx) else if (at <= EDGE_DP) minOf(px, 0) else px
    }

    private fun NativeViewProjection.edgeX(at: Float, density: Float) = edge(at, widthDp, widthPx, leftDp, leftPx, density, isUpright())

    private fun NativeViewProjection.edgeY(at: Float, density: Float) = edge(at, heightDp, heightPx, topDp, topPx, density, isUpright())

    /** The part of the placed view that the clips of [box] leave, or null for all of it. */
    fun clipOf(box: NativeViewProjection, density: Float): Rect? {
        val l = box.edgeX(box.localClipLeftDp, density).coerceIn(0, widthPx)
        val t = box.edgeY(box.localClipTopDp, density).coerceIn(0, heightPx)
        val r = box.edgeX(box.localClipRightDp, density).coerceIn(l, widthPx)
        val b = box.edgeY(box.localClipBottomDp, density).coerceIn(t, heightPx)
        return if (l > 0 || t > 0 || r < widthPx || b < heightPx) Rect(l, t, r, b) else null
    }

    /** [covers], the boxes in front of the layout box [box], as they lie over the placed view. */
    fun fitCovers(
        box: NativeViewProjection, covers: List<NativeViewProjection.BackdropLayer>, density: Float,
    ): List<NativeViewProjection.BackdropLayer> {
        if (covers.isEmpty() || !box.isUpright()) return covers
        fun x(at: Float) = box.edgeX(at, density) / density
        fun y(at: Float) = box.edgeY(at, density) / density
        return covers.map { cover ->
            val turned = cover.relMatrix?.copyOf()?.also {
                it[2] += box.leftDp - leftPx / density
                it[5] += box.topDp - topPx / density
            }
            NativeViewProjection.BackdropLayer(
                fullCoverage = false,
                leftDp = if (turned == null) x(cover.leftDp) else cover.leftDp,
                topDp = if (turned == null) y(cover.topDp) else cover.topDp,
                rightDp = if (turned == null) x(cover.rightDp) else cover.rightDp,
                bottomDp = if (turned == null) y(cover.bottomDp) else cover.bottomDp,
                radiiDp = cover.radiiDp,
                relMatrix = turned,
                clipRectDp = cover.clipRectDp?.let { floatArrayOf(x(it[0]), y(it[1]), x(it[2]), y(it[3])) },
            )
        }
    }

    /** Whether [over] shows through the canvas above a visible part of this view. */
    fun liesUnder(over: NativeBinding): Boolean {
        val own = shown ?: return false
        val other = over.shown ?: return false
        return viewport.z < over.viewport.z &&
            own.visLeft < other.visRight && other.visLeft < own.visRight &&
            own.visTop < other.visBottom && other.visTop < own.visBottom
    }

    /** Draw the view in its scroller's recording, which already holds what lies behind it. */
    fun drawInRow(canvas: Canvas, opacity: Float) {
        val w = widthPx.toFloat()
        val h = heightPx.toFloat()
        val alpha = (opacity * 255f).roundToInt().coerceIn(0, 255)
        val save = if (alpha < 255) canvas.saveLayerAlpha(0f, 0f, w, h, alpha) else canvas.save()
        val radii = radiiPx
        if (radii != null) {
            canvas.clipPath(Path().apply { addRoundRect(0f, 0f, w, h, radii, Path.Direction.CW) })
        } else {
            canvas.clipRect(0f, 0f, w, h)
        }
        container.drawContent(canvas)
        canvas.restoreToCount(save)
    }

    // The platform reports the child's entire box even when a scrolling parent clips it.
    fun clipAccessibility(info: AccessibilityNodeInfo) {
        val clip = clipRect ?: return
        if (scale != 1f || scaleY != 1f || rotation != 0f) return
        val origin = IntArray(2)
        container.getLocationOnScreen(origin)
        val bounds = Rect()
        info.getBoundsInScreen(bounds)
        bounds.set(
            maxOf(bounds.left, origin[0] + clip.left),
            maxOf(bounds.top, origin[1] + clip.top),
            minOf(bounds.right, origin[0] + clip.right),
            minOf(bounds.bottom, origin[1] + clip.bottom),
        )
        if (bounds.isEmpty) {
            bounds.set(0, 0, 0, 0)
            info.isVisibleToUser = false
        }
        info.setBoundsInScreen(bounds)
    }
}

/** Whether the view is only moved and cut to a rectangle. */
internal fun NativeViewProjection.isUpright() =
    scale == 1f && scaleY == 1f && rotationDeg == 0f && localClipQuadDp == null

/** A separate opaque Android surface can translate and receive rectangular clipping. */
internal fun NativeViewProjection.supportsSeparateSurface() =
    alpha == 1f && isUpright()

internal class FailedPresentation(
    context: Context,
    events: ExactNativeEvents,
    retry: () -> Unit,
) : ExactNativeInstance(events) {
    override val view = Button(context).apply {
        text = "View unavailable. Retry"
        setOnClickListener { retry() }
    }

    init {
        events.message("""{"exact:event":"presentationFailed","args":["unsupportedPlacement"]}""")
    }

    override fun setProps(props: Map<String, String>) {}
    override fun destroy() {
        view.setOnClickListener(null)
    }
}

internal class NativeSize(
    val node: Int,
    val generation: Int,
    val width: Float,
    val height: Float,
    val firstBaseline: Float?,
)

/** Hands the sizes that native views report to the engine, on the session's owner thread. */
internal class NativeSizes(
    private val take: (handle: Long, revision: Long, size: NativeSize) -> Boolean = { handle, revision, size ->
        val baseline = size.firstBaseline ?: Float.NaN
        NativeMeasurement.report(handle, revision, size.node, size.generation, size.width, size.height, baseline)
    },
) {
    private val waiting = LinkedHashMap<Int, NativeSize>(2)

    /** The engine takes no size while an update is on its way to the screen, so a refused one waits. */
    fun send(handle: Long, revision: Long, size: NativeSize): Boolean {
        val taken = take(handle, revision, size)
        if (taken) waiting.remove(size.node) else waiting[size.node] = size
        return taken
    }

    /** `revision` has just reached the screen. A size that is refused now belongs to a view that is gone. */
    fun sendAgain(handle: Long, revision: Long) {
        for (size in waiting.values) take(handle, revision, size)
        waiting.clear()
    }
}

internal fun NativeViewHostSlot.sendWaitingSizes(handle: Long, revision: Long) =
    shared.sizes.sendAgain(handle, revision)

internal object NativeMeasurement {
    @JvmStatic external fun report(
        handle: Long, revision: Long, node: Int, generation: Int, width: Float, height: Float, baseline: Float,
    ): Boolean
}

internal fun NativeViewHostSlot.observeNativeUpdates(
    retry: (CommandTargets) -> Unit,
    measure: ((Long) -> Boolean) -> Unit,
) {
    shared.onRetry = retry
    shared.onIntrinsicSize = { rev, node, gen, width, height, baseline ->
        val size = NativeSize(node, gen, width, height, baseline)
        measure { handle -> shared.sizes.send(handle, rev, size) }
    }
}

/**
 * Assign strictly increasing negative z-order behind the canvas (z == 0f) in the scene's one paint
 * order of videos and native views. Overlapping underlays then stack consistently without a surface
 * being detached or lifted above the canvas or a field. Window overlays keep the same order above all.
 */
internal fun Map<Int, Float>.stack(visibleIds: List<Int>, bindings: Map<Int, NativeBinding>) {
    for (id in visibleIds) {
        val binding = bindings[id] ?: continue
        val underlayZ = this[id] ?: continue
        val targetZ = if (binding.isOverlay) underlayZ + size + 1f else underlayZ
        if (binding.viewport.z != targetZ) binding.viewport.z = targetZ
    }
}
