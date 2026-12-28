package exact.android

import android.view.MotionEvent

/**
 * Each `touch-action`, the policy that the engine sends for it, and the ways a finger can then move to scroll the
 * page. `gestures_tests.rs` checks the policies against the engine.
 */
private val TOUCH_ACTIONS = listOf(
    Triple("auto", 0, "left right up down"),
    Triple("none", 1, ""),
    Triple("pan-x", 2, "left right"),
    Triple("pan-y", 3, "up down"),
    Triple("pan-left", 257, "right"),
    Triple("pan-right", 258, "left"),
    Triple("pan-up", 513, "down"),
    Triple("pan-down", 515, "up"),
    Triple("pan-left pan-y", 259, "right up down"),
    Triple("pan-right pan-y", 256, "left up down"),
    Triple("pan-x pan-up", 514, "left right down"),
    Triple("pan-x pan-down", 512, "left right up"),
    Triple("manipulation", 0, "left right up down"),
    Triple("pan-x pan-y", 0, "left right up down"),
    Triple("pan-left pan-up", 769, "right down"),
    Triple("pan-left pan-down", 771, "right up"),
    Triple("pan-right pan-up", 770, "left down"),
    Triple("pan-right pan-down", 768, "left up"),
    Triple("pinch-zoom", 0, "left right up down"),
    Triple("pan-y pinch-zoom", 3, "up down"),
    Triple("pan-up pinch-zoom", 513, "down"),
    Triple("pan-down pinch-zoom", 515, "up"),
    Triple("pan-x pinch-zoom", 2, "left right"),
    Triple("pan-x pan-y pinch-zoom", 0, "left right up down"),
    Triple("pan-x pan-up pinch-zoom", 514, "left right down"),
    Triple("pan-x pan-down pinch-zoom", 512, "left right up"),
    Triple("pan-left pinch-zoom", 257, "right"),
    Triple("pan-left pan-y pinch-zoom", 259, "right up down"),
    Triple("pan-left pan-up pinch-zoom", 769, "right down"),
    Triple("pan-left pan-down pinch-zoom", 771, "right up"),
    Triple("pan-right pinch-zoom", 258, "left"),
    Triple("pan-right pan-y pinch-zoom", 256, "left up down"),
    Triple("pan-right pan-up pinch-zoom", 770, "left down"),
    Triple("pan-right pan-down pinch-zoom", 768, "left up"),
)

private const val PAGER = 1
private const val FEED = 2
private const val ROW = 3
private const val PANEL = 4

private const val CANCEL = 69
private const val PAN = 29

private typealias RowReport = (Int, Int, String) -> Unit
private typealias RowCanvas = (SceneState, (Int) -> Unit, RowReport) -> ExactCanvasView

/**
 * A row in a feed that goes up and down, in a pager that turns to both sides. Places are in dp. The [holder] has the
 * policy: the row, the feed, or a panel between the feed and the pager.
 */
private class SwipeRow(
    create: RowCanvas, policy: Int, rtl: Boolean = false, holder: Int = ROW,
) {
    val scene = SceneState()
    val told = ArrayList<Int>()
    private val canvas = create(scene, {}) { id, kind, _ -> if (id == holder) told += kind }
    private val pager get() = scene.nodes.getValue(PAGER)
    private val feed get() = scene.nodes.getValue(FEED)

    init {
        val turned = if (rtl) FLAG_LAYOUT_RTL else 0
        scene.publish(1, true, listOf(
            ToggleBox(PAGER, 0, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS or turned, listOf(PANEL)),
            ToggleBox(PANEL, PAGER, listOf(400f, 0f, 400f, 700f), children = listOf(FEED), pointer = true.takeIf { holder == PANEL }),
            ToggleBox(FEED, PANEL, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS or turned, listOf(ROW)),
            ToggleBox(ROW, FEED, listOf(0f, 400f, 400f, 300f), pointer = true.takeIf { holder == ROW }),
        ))
        pager.contentWidth = 1200f
        feed.contentHeight = 2000f
        pager.leftward = rtl
        pager.scrollX = 400f
        feed.scrollY = 300f
        scene.nodes.getValue(holder).motion = CanvasMotion(0, 0, policy, 0f, 0f, 1f, null)
    }

    private fun send(action: Int, x: Int, y: Int) {
        val event = MotionEvent.obtain(1L, 20L, action, x * 2f, y * 2f, 0)
        canvas.onTouchEvent(event)
        event.recycle()
    }

    /** Move a finger from the middle of the row by each of the [steps], and tell which scroller went. */
    fun drag(vararg steps: Pair<Int, Int>): String {
        send(MotionEvent.ACTION_DOWN, 200, 250)
        for ((dx, dy) in steps) send(MotionEvent.ACTION_MOVE, 200 + dx, 250 + dy)
        val went = when {
            pager.scrollX != 400f -> "pager"
            feed.scrollY != 300f -> "feed"
            else -> ""
        }
        val (dx, dy) = steps.last()
        send(MotionEvent.ACTION_UP, 200 + dx, 250 + dy)
        return went
    }
}

private val WAYS = mapOf("left" to (-90 to 2), "right" to (90 to 2), "up" to (2 to -90), "down" to (2 to 90))

internal fun testTouchActionDirections(create: RowCanvas) {
    for ((action, policy, allowed) in TOUCH_ACTIONS) for (rtl in listOf(false, true)) for ((way, step) in WAYS) {
        val scrolls = if (way in allowed.split(' ')) { if (way == "left" || way == "right") "pager" else "feed" } else ""
        val name = "touch-action=\"$action\", a finger that moves $way, rtl=$rtl"
        val row = SwipeRow(create, policy, rtl)
        requireHybridEquals(scrolls, row.drag(step), name)
        // The page takes the finger from the row only when it scrolls.
        requireHybridEquals(scrolls != "", CANCEL in row.told, "$name takes the pointer")
        // With `auto`, a pan has every way that no scroller inside it takes. Any other value leaves the open ways to the page.
        val pans = SwipeRow(create, policy or 4, rtl)
        val free = scrolls == "" || policy == 0
        requireHybridEquals(if (free) "" else scrolls, pans.drag(step), "$name with a pan")
        requireHybridEquals(free, PAN in pans.told, "$name starts the pan")
        // Around the feed, the value counts only for the pager. A closed way does not reach the feed when the finger turns.
        val across = way == "left" || way == "right"
        val panel = SwipeRow(create, policy, rtl, PANEL)
        val turned = if (across) panel.drag(step, step.first to 200) else panel.drag(step)
        requireHybridEquals(if (across) scrolls else "feed", turned, "$name around the feed")
        requireHybridEquals(!across || scrolls != "", CANCEL in panel.told, "$name around the feed takes the pointer")
    }

    val leftward = TOUCH_ACTIONS.first { it.first == "pan-left pan-y" }.second
    for (rtl in listOf(false, true)) {
        fun row() = SwipeRow(create, leftward, rtl)
        requireHybridEquals("", row().drag(-60 to 0, 90 to 0), "a finger that turns back does not reach the pager")
        requireHybridEquals("", row().drag(-60 to 0, -60 to 200), "a finger that turns down does not reach the feed")
        requireHybridEquals("pager", row().drag(120 to 0, 40 to 0), "the pager keeps a finger that turns back")
        // The feed does not scroll to the sides, so its own policy counts for the pager around it.
        requireHybridEquals("", SwipeRow(create, leftward, rtl, FEED).drag(-90 to 2), "a policy on the feed")
        requireHybridEquals("pager", SwipeRow(create, leftward, rtl, FEED).drag(90 to 2), "a policy on the feed")
        // The row starts at the left side of the screen, and the finger 200 dp from it.
        for (band in listOf(100f, 300f)) {
            fun near() = SwipeRow(create, leftward or 4 or (band.toBits() shl 1), rtl)
            val pan = near()
            requireHybridEquals("", pan.drag(-90 to 2), "a pan that starts within $band dp")
            requireHybridEquals(band == 300f, PAN in pan.told, "a pan that starts within $band dp")
            requireHybridEquals("pager", near().drag(90 to 2), "the pager around a pan that starts within $band dp")
        }
    }
}
