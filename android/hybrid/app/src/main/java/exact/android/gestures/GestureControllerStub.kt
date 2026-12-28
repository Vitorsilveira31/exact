package exact.android

import android.graphics.Canvas
import android.view.MotionEvent
import android.view.View

internal const val GESTURE_TRANSFORMS = false

@Suppress("UNUSED_PARAMETER")
class GestureController(
    private val hostView: View,
    internal val scene: SceneState,
    internal val density: Float,
    touchSlopDp: Float,
    internal val onCommit: (Int, Int, String) -> Unit,
    onAutoScroll: (SceneNode, Boolean) -> Unit,
    onTransformsChanged: () -> Unit,
) : CanvasGestureState() {
    class TransformState : GestureTransform()
    enum class TouchDecision { PASS_THROUGH, CLAIMED, IGNORE_POINTER, RELEASE_HANDOFF, CANCEL_HANDOFF }
    internal val canvasRoot get() = (hostView as? ExactCanvasView)?.renderRootOverride ?: 0
    internal val handoffPointerId get() = -1
    internal val autoScrollListId get() = 0
    internal var pressWaits: Boolean
        get() = false
        set(_) {}

    internal var onTransformUpdated: (() -> Unit)? = null
    val hiddenReorderRowId get() = 0

    fun syncFromScene() {
        fun missing(channel: String): Nothing = error("Rebuild with the gesture controller for $channel")
        if (scene.gestureNodeIds.isNotEmpty()) missing("gestures")
        if (scene.reorderLists.isNotEmpty() || scene.reorderHandles.isNotEmpty()) missing("reorder")
        for (id in scene.motionIds) {
            val motion = scene.nodes[id]?.motion ?: continue
            if (motion.kind != 0) missing("gesture handles")
            if (motion.run { timing ?: opacityTiming ?: translateTiming ?: rotateTiming } != null) missing("transitions")
            if (motion.hasScale) missing("scale")
        }
    }

    fun hasGestures() = false
    fun hasActiveTransforms() = false
    fun transformFor(id: Int): TransformState? = scene.zoomed(id, scene.transforms.visual(id, null))
    internal fun forEachMoved(visit: (Int) -> Unit) {}
    internal fun fadesFrom(id: Int) = Float.NaN
    fun isAnimating() = false
    internal fun showsClear(node: SceneNode) = false
    internal fun swapFills() {}
    fun releaseSettlement(id: Int, wireKind: Int): (() -> Unit)? = null
    fun onTouchEvent(event: MotionEvent, chain: IntArray, scrollId: Int) = TouchDecision.PASS_THROUGH
    internal fun retireScrollHandoff(id: Int) = false
    internal fun claimDrag(
        hit: CanvasHitResult?, event: MotionEvent, downX: Float, downY: Float, scrolling: Boolean,
    ) = LAYOUT_PANS && beginLayoutPan(hit, event, downX, downY) {}
    fun isReorderAutoScrolling() = false
    fun drawReorderOverlay(canvas: Canvas, drawRowBody: (Canvas, SceneNode) -> Unit) {}
    fun reorderAvailableActions(handleNode: Int): Array<String>? = null
    fun performReorderAction(handleNode: Int, kind: Int, targetListNode: Long) = false
    fun rejectReorderHold() {}
    fun destroy() {}
}
