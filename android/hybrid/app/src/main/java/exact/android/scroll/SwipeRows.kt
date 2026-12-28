package exact.android

import android.animation.ValueAnimator
import android.widget.OverScroller
import kotlin.math.roundToInt

internal const val SWIPE_ROWS = true

internal fun swipeRows(view: ExactCanvasView, scene: SceneState) = SwipeRows(view, scene)

/**
 * Closes a row's swipe actions when the person drags another row or taps elsewhere (LLP 1263.004 D14).
 * A row closes on a scroller of its own, because the finger can move another row meanwhile.
 */
internal class SwipeRows(private val view: ExactCanvasView, private val scene: SceneState) : Runnable {
    private val scroller = OverScroller(view.context)
    private var closing: ScrollOwner? = null
    private var at = 0f

    val rowCloses get() = closing != null

    /** A finger, a wheel or an accessibility action scrolls [node] sideways. */
    fun rowMoves(node: SceneNode) {
        if (!node.isSwipeRow) return
        if (closing?.matches(node) == true) stop()
        closeRows(except = node.id)
    }

    /** An offset that the app writes takes the closing row over, and its report says where the row rests. */
    fun rowsWritten() {
        val row = closing ?: return
        scene.interruptScroll(row.id, across = true, glide = false) { stop() }
    }

    /**
     * The finger that did not drag lifts [dx] and [dy] from where it landed. A tap on a row's own action
     * leaves the row to the app, also while the action is disabled.
     */
    fun rowLift(dx: Float, dy: Float) {
        if (ExactCanvasView.exceededTouchSlop(dx, dy, view.touchSlop.toFloat())) return
        val top = view.downHit?.topId ?: 0
        val row = scene.nodes[top]?.let { scene.nodes[it.parentId] }?.takeIf { it.isSwipeRow }
        closeRows(except = if (row != null && row.children.first() != top) row.id else 0)
    }

    fun closeRows(except: Int = 0) {
        val open = scene.nodes.values.filter {
            it.isSwipeRow && it.id != except && closing?.matches(it) != true && it.showsActions() &&
                scene.canReplayScroll(it, view.renderRootOverride)
        }
        for (row in open) {
            finishRows()
            // The row can still glide to a stop. The place where that ends is no rest.
            if (view.movingScroll == row.id) view.stopScroll(held = true)
            if (SCROLL_SNAP) view.settles?.take(row)
            view.reports.slid(row, rested = false)
            closing = ScrollOwner(row)
            at = row.scrollX
            val density = view.density
            val from = (at * density).roundToInt()
            scroller.startScroll(from, 0, (row.closedOffset() * density).roundToInt() - from, 0)
            if (ValueAnimator.areAnimatorsEnabled()) view.postOnAnimation(this) else finishRows()
        }
    }

    override fun run() = step(jump = false)

    fun finishRows() = step(jump = true)

    private fun step(jump: Boolean) {
        val row = closing?.let { owner -> scene.nodes[owner.id]?.takeIf(owner::matches) } ?: return stop()
        // A new layout can move the row meanwhile. Its own place for the content counts then.
        val glides = !jump && scroller.computeScrollOffset() && !scroller.isFinished && row.scrollX == at
        at = if (glides) scroller.currX / view.density else row.closedOffset()
        if (glides) view.postOnAnimation(this) else stop()
        slide(row, rested = !glides)
    }

    // The tap that closes the row can press a control, which keeps its ripple.
    private fun slide(row: SceneNode, rested: Boolean) {
        val report = row.moveScroll(at, row.scrollY)
        if (view.nativeViewsEnabled) scene.nativeViewLayoutSeq++
        view.onLocalScroll()
        view.ax.scrolled(row)
        if (report) view.reports.offer(row, force = rested)
        view.reports.slid(row, rested)
        view.invalidate()
    }

    private fun stop() {
        closing = null
        view.removeCallbacks(this)
    }

    private fun SceneNode.closedOffset() = scene.nearestStop(this, true, if (leftward) maxScrollX else 0f)

    /** A row that nobody dragged can stand before the inset of its content. */
    private fun SceneNode.showsActions() =
        if (leftward) scrollX <= closedOffset() - 1f else scrollX >= closedOffset() + 1f
}
