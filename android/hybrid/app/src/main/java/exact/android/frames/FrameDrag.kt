package exact.android

import android.view.MotionEvent
import android.view.View
import android.view.ViewConfiguration

/**
 * Gives a drag to the canvas when the page cannot scroll that way. A frame as tall as its
 * document would otherwise hold every drag that starts on it.
 */
internal class FrameDrag(private val canvas: ExactCanvasView, private val page: View, private val id: Int) {
    private val origin = IntArray(2)
    private var down: MotionEvent? = null
        set(value) {
            field?.recycle()
            field = value
        }
    private var handed = false

    /** Ends the drag that the canvas has, when its frame leaves or another contact starts. */
    fun cancel() {
        val start = down.takeIf { handed }
        handed = false
        start?.dispatchCancel { toCanvas(it) }
        down = null
    }

    fun dispatch(event: MotionEvent, toPage: (MotionEvent) -> Boolean): Boolean {
        val start = down
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                cancel()
                down = MotionEvent.obtain(event)
            }
            // A pinch and a hold belong to the page.
            MotionEvent.ACTION_POINTER_DOWN -> if (!handed) down = null
            MotionEvent.ACTION_MOVE -> if (start != null && !handed) {
                val dx = event.rawX - start.rawX
                val dy = event.rawY - start.rawY
                if (event.eventTime - event.downTime >= ViewConfiguration.getLongPressTimeout()) {
                    down = null
                } else if (ExactCanvasView.exceededTouchSlop(dx, dy, canvas.touchSlop.toFloat())) {
                    if (!pageScrolls(dx, dy) && appScrolls(start, dx, dy) && toCanvas(start)) {
                        handed = true
                        event.dispatchCancel { toPage(it) }
                    } else down = null
                }
            }
        }
        val handled = if (handed) toCanvas(event) else toPage(event)
        if (event.actionMasked == MotionEvent.ACTION_UP || event.actionMasked == MotionEvent.ACTION_CANCEL) {
            down = null
            handed = false
        }
        return handled
    }

    private fun pageScrolls(dx: Float, dy: Float) =
        if (horizontalDrag(dx, dy)) page.canScrollHorizontally(if (dx < 0f) 1 else -1)
        else page.canScrollVertically(if (dy < 0f) 1 else -1)

    private fun appScrolls(start: MotionEvent, dx: Float, dy: Float) = onCanvas(start) {
        val hit = canvas.hitTest(it.x / canvas.density, it.y / canvas.density)
        // A list too short to scroll can still be pulled to refresh.
        if (PULL_REFRESH && canvas.scene.pullTarget(hit, dx, dy) != null) return@onCanvas true
        val lock = hit.choose(canvas.scene, dx, dy)
        // Without a scroller that can move, the lock names one that has nothing more to show.
        val node = canvas.scene.nodes[lock.nodeId]
        if (horizontalDrag(dx, dy)) lock.axis == ExactCanvasView.SCROLL_AXIS_X && node?.canScrollX == true
        else lock.axis == ExactCanvasView.SCROLL_AXIS_Y && node?.canScrollY == true
    }

    private fun toCanvas(event: MotionEvent) =
        onCanvas(event) { canvas.dispatchNativeViewHandoffTouch(id, it) }

    // The frame moves under the finger while the canvas scrolls, so its own coordinates do not serve.
    private inline fun onCanvas(event: MotionEvent, use: (MotionEvent) -> Boolean): Boolean {
        canvas.getLocationOnScreen(origin)
        val mapped = MotionEvent.obtain(event)
        return try {
            mapped.setLocation(event.rawX - origin[0], event.rawY - origin[1])
            use(mapped)
        } finally {
            mapped.recycle()
        }
    }
}
