package exact.android

import android.widget.OverScroller

internal const val SCROLL_DRAGS = true

private const val SCROLL_DRAG_START = 40
private const val SCROLL_DRAG_END = 65

internal fun scrollDrags(view: ExactCanvasView, scene: SceneState) = ScrollDrags(view, scene)

/** Tells a scroller's listeners that a finger began to drag it, and once that the drag ended. */
internal class ScrollDrags(private val view: ExactCanvasView, private val scene: SceneState) {
    private var id = 0
    private var generation = 0

    fun began(node: SceneNode) {
        if (node.flags and FLAG_SCROLL_DRAGS == 0) return
        id = node.id
        generation = node.generation
        view.commitGesture(id, SCROLL_DRAG_START, "")
    }

    /**
     * The finger lifted at [velocity] pixels a second, positive as the offset grows, and [fling] moves
     * the scroller on. A cancelled drag has neither.
     */
    fun ended(across: Boolean = false, velocity: Float = 0f, fling: OverScroller? = null) {
        val node = scene.nodes[id]?.takeIf { it.generation == generation }
        id = 0
        if (node == null) return
        val density = view.primitives.density
        var left = node.scrollX
        var top = node.scrollY
        if (fling != null) if (across) left = fling.finalX / density else top = fling.finalY / density
        // Core can have moved the rows under this finger. The canvas's own offset follows later.
        if (LIST_PLACEMENT) top = scene.placements.shownScrollY(scene, node, top)
        // Zero, not minus zero, when the finger rests.
        val speed = velocity / density / 1000f + 0f
        val release = if (across) "$speed,0" else "0,$speed"
        // Bounded and widened as a scroll report is, so that the offset at rest equals this one.
        val target = "${left.coerceIn(0f, node.maxScrollX).toDouble()},${top.coerceIn(0f, node.maxScrollY).toDouble()}"
        view.commitGesture(node.id, SCROLL_DRAG_END, "$release,$target,${if (fling != null) 1 else 0}")
    }
}
