package exact.android

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.os.Bundle
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction

private const val ACCENT = 0xff0b57d0.toInt()
private const val REST = 0x330b57d0
private const val RED = 0xffcc0000.toInt()
private const val GREEN = 0xff00aa00.toInt()
private const val GREY = 0xffcccccc.toInt()
private const val PAGE = 1
private const val LEVEL = 2

/** One unit of a range from 0 to 10 is 10 dp on a box of this width. */
private fun level(range: List<Float>, flags: Int = 0, height: Float = 48f, parts: SliderParts = SliderParts()) =
    ToggleBox(LEVEL, PAGE, listOf(20f, 100f, 104f, height), KIND_RANGE, flags, ink = ACCENT, range = range, parts = parts)

private fun SceneState.show(revision: Long, box: ToggleBox) {
    val page = ToggleBox(PAGE, 0, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS, listOf(LEVEL))
    publish(revision, revision == 1L, listOf(page, box))
    nodes.getValue(PAGE).contentHeight = 2000f
}

internal fun testSliders() {
    pictures()
    steps()
    val scene = SceneState()
    scene.show(1, level(listOf(2f, 0f, 10f, 1f)))
    requireThrows("a value outside of its range") { scene.show(2, level(listOf(11f, 0f, 10f, 1f))) }
    scene.publish(3, true, listOf(ToggleBox(9, 0, listOf(0f, 0f, 9f, 9f))))
    check(scene.sliders.isEmpty()) { "a removed slider is forgotten" }
}

private fun pictures() {
    fun picture(value: Float, flags: Int = 0, height: Int = 48, parts: SliderParts = SliderParts()): Bitmap {
        val scene = SceneState()
        scene.show(1, level(listOf(value, 0f, 10f, 0f), flags, height.toFloat(), parts))
        val pixels = Bitmap.createBitmap(104, height, Bitmap.Config.ARGB_8888)
        Canvas(pixels).drawSlider(scene, scene.nodes.getValue(LEVEL), 104f, height.toFloat(), 1f, Paint())
        return pixels
    }
    for (rtl in listOf(false, true)) {
        fun x(at: Int) = if (rtl) 103 - at else at
        picture(2f, if (rtl) FLAG_LAYOUT_RTL else 0).expect(
            "a fifth, rtl $rtl", (x(6) to 24) to ACCENT, (x(6) to 14) to 0, (x(17) to 24) to 0,
            (x(21) to 24) to ACCENT, (x(21) to 4) to ACCENT, (x(21) to 1) to 0, (x(27) to 24) to 0,
            (x(40) to 24) to REST, (x(40) to 33) to 0, (x(95) to 24) to ACCENT,
        )
    }
    picture(0f).expect("the start", (2 to 24) to ACCENT, (20 to 24) to REST, (95 to 24) to ACCENT)
    picture(10f).expect("the end", (101 to 24) to ACCENT, (80 to 24) to ACCENT)
    picture(5f, height = 22).expect("a low box", (51 to 2) to ACCENT, (30 to 11) to ACCENT, (30 to 5) to 0)
    val colours = SliderParts(track = GREY, fill = GREEN, thumb = RED)
    val styled = SliderParts(GREY, GREEN, RED, trackHeight = 6f, thumbWidth = 20f)
    for (rtl in listOf(false, true)) {
        val side = if (rtl) FLAG_LAYOUT_RTL else 0
        fun x(at: Int) = if (rtl) 103 - at else at
        // Only the end of the fill and the thumb move between the two values.
        for ((value, thumb) in listOf(2.5f to 31, 7.5f to 73)) picture(value, side, parts = styled).expect(
            "a round thumb at $value, rtl $rtl", (x(4) to 24) to GREEN, (x(thumb - 12) to 24) to GREEN,
            (x(thumb) to 24) to RED, (x(thumb) to 16) to RED, (x(thumb) to 12) to 0, (x(thumb - 8) to 24) to RED,
            (x(thumb + 12) to 24) to GREY, (x(90) to 24) to GREY, (x(4) to 29) to 0, (x(90) to 19) to 0,
        )
        picture(2f, side, parts = colours).expect(
            "colours keep the platform's shape, rtl $rtl", (x(6) to 24) to GREEN, (x(17) to 24) to 0, (x(21) to 4) to RED,
            (x(27) to 24) to 0, (x(40) to 24) to GREY, (x(40) to 31) to GREY,
        )
    }
    picture(5f, parts = SliderParts(fill = GREEN)).expect(
        "a fill alone", (30 to 24) to GREEN, (51 to 4) to ACCENT, (75 to 24) to REST,
    )
    picture(5f, FLAG_DISABLED, parts = styled).expect(
        "a disabled slider", (30 to 24) to ACCENT, (51 to 24) to ACCENT, (75 to 24) to GREY,
    )
    picture(5f, height = 10, parts = styled).expect("a thumb in a low box", (51 to 1) to RED, (46 to 1) to 0)
}

private fun steps() {
    fun slider(vararg range: Float) = SceneState().run {
        show(1, level(range.toList()))
        sliders.getValue(nodes.getValue(LEVEL))
    }
    val tenths = slider(0f, 0f, 1f, 0.1f)
    requireHybridEquals(
        listOf("0.0", "0.1", "0.2", "0.3", "0.4", "0.5", "0.6", "0.7", "0.8", "0.9", "1.0"),
        List(11) { "${tenths.stop(it * 0.1 + 0.03)}" }, "steps of a tenth",
    )
    val uneven = slider(1f, 1f, 10f, 4f)
    requireHybridEquals(listOf(1f, 5f, 9f, 9f), listOf(-3.0, 4.0, 7.0, 99.0).map(uneven::stop), "the last step fits")
    val free = slider(0f, 0f, 1f, 0f)
    requireHybridEquals(0.123f, free.stop(0.123), "no step")
}

internal fun interface SliderCanvas {
    fun create(scene: SceneState, heard: (Int, String) -> Unit): ExactCanvasView
}

/** Drives a canvas of two pixels to the dp. The value 2 lies at 84 px, and one unit takes 20. */
private class Finger(
    canvases: SliderCanvas, value: Float = 2f, flags: Int = 0, val range: List<Float> = listOf(0f, 10f, 1f),
    val parts: SliderParts = SliderParts(),
) {
    val scene = SceneState()
    val heard = ArrayList<String>()
    val answers = ArrayList<() -> Unit>()
    private var revision = 0L
    private var time = 0L

    init {
        app(value, flags)
    }

    val canvas: ExactCanvasView = canvases.create(scene) { kind, sent ->
        heard += (if (kind == 19) "input " else "change ") + sent
        answer(kind)
    }

    private fun answer(kind: Int) {
        canvas.releaseSettlement(LEVEL, kind)?.let(answers::add)
    }

    val node get() = scene.nodes.getValue(LEVEL)
    val shown get() = scene.sliders.getValue(node).shown

    /** The app publishes a value, and the edits so far count as answered. */
    fun app(value: Float, flags: Int = 0) {
        scene.show(++revision, level(listOf(value) + range, flags, parts = parts))
        answers.forEach { it() }
        answers.clear()
    }

    fun touch(action: Int, x: Int, y: Int = 248) {
        time += 20
        val event = MotionEvent.obtain(1L, time, action, x.toFloat(), y.toFloat(), 0)
        check(canvas.onTouchEvent(event)) { "unhandled touch $action" }
        event.recycle()
    }

    fun down(x: Int) = touch(MotionEvent.ACTION_DOWN, x)
    fun move(x: Int, y: Int = 248) = touch(MotionEvent.ACTION_MOVE, x, y)
    fun up(x: Int, y: Int = 248) = touch(MotionEvent.ACTION_UP, x, y)

    fun expect(name: String, value: Float, vararg events: String) {
        requireHybridEquals(events.toList(), heard, name)
        requireHybridEquals(value, shown, "$name, the value shown")
        heard.clear()
    }
}

private fun ExactCanvasView.forTest(name: String): Any? = javaClass.getField(name).get(this)

internal fun testSliderTouches(canvases: SliderCanvas) {
    fun finger(value: Float = 2f, flags: Int = 0) = Finger(canvases, value, flags)
    finger().run {
        down(84)
        move(90)
        expect("a touch that rests", 2f)
        move(124)
        move(84)
        up(84)
        app(2f)
        expect("a drag that comes back", 2f, "input 4.0", "input 2.0")
        requireHybridEquals(2, canvas.forTest("hapticsForTest"), "one tick for each step")
    }
    // The middle of a thumb of 20 dp goes from 60 px to 228 px.
    for (start in listOf(60, 228)) Finger(canvases, if (start == 60) 0f else 10f, parts = SliderParts(thumbWidth = 20f)).run {
        val end = 288 - start
        down(start)
        move(144)
        move(end)
        up(end)
        val last = if (start == 60) 10f else 0f
        expect("a drag of a round thumb from $start to the other end", last, "input 5.0", "input $last", "change $last")
    }
    finger().run {
        down(84)
        move(124)
        touch(MotionEvent.ACTION_CANCEL, 124)
        expect("a touch that is taken back", 2f, "input 4.0", "input 2.0")
    }
    finger().run {
        down(204)
        up(204)
        expect("a press on the track", 8f, "input 8.0", "change 8.0")
        app(8f)
        expect("the app's value", 8f)
        down(208)
        up(208)
        expect("a press on the thumb", 8f)
        down(84)
        up(84)
        app(8f)
        expect("a value that the app keeps", 8f, "input 2.0", "change 2.0")
    }
    finger().run {
        down(84)
        move(144)
        scene.show(20, level(listOf(3f, 0f, 10f, 1f)))
        expect("a finger keeps its place while the app answers", 5f, "input 5.0")
        scene.show(21, level(listOf(3f, 0f, 10f, 1f), FLAG_DISABLED))
        move(164)
        up(164)
        answers.forEach { it() }
        expect("a slider that is disabled under the finger", 3f)
    }
    finger().run {
        val page = scene.nodes.getValue(PAGE)
        down(124)
        move(130, 188)
        move(204, 180)
        up(204, 180)
        expect("a drag along the page", 2f)
        check(page.scrollY > 0f) { "the page scrolls: ${page.scrollY}" }
    }
    finger(flags = FLAG_DISABLED).run {
        down(204)
        up(204)
        expect("a disabled slider", 2f)
    }
    finger(flags = FLAG_LAYOUT_RTL).run {
        down(204)
        up(204)
        expect("a press from right to left", 2f)
        down(104)
        up(104)
        expect("a press near its start", 7f, "input 7.0", "change 7.0")
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        expect("an arrow to its start", 6f, "input 6.0", "change 6.0")
    }
    finger().run {
        down(84)
        up(84)
        key(KeyEvent.KEYCODE_DPAD_RIGHT)
        key(KeyEvent.KEYCODE_MOVE_END)
        key(KeyEvent.KEYCODE_DPAD_UP)
        key(KeyEvent.KEYCODE_PAGE_DOWN)
        val moves = listOf("3.0", "10.0", "9.0").flatMap { listOf("input $it", "change $it") }
        expect("keys", 9f, *moves.toTypedArray())
        check(!key(KeyEvent.KEYCODE_A)) { "another key" }
        val page = scene.nodes.getValue(PAGE)
        page.flags = page.flags or FLAG_COVERED
        check(!key(KeyEvent.KEYCODE_DPAD_UP) && heard.isEmpty()) { "a key moves a slider that another page covers" }
    }
    Finger(canvases, 30f, range = listOf(0f, 100f, 0f)).run {
        fun info() = AccessibilityNodeInfo().also { scene.describeSlider(it, node) }
        val range = info().rangeInfo
        requireHybridEquals(listOf(0f, 100f, 30f), range.run { listOf(min, max, current) }, "the range read out")
        requireHybridEquals("30", info().stateDescription, "the value read out")
        node.text = "30 seconds"
        requireHybridEquals("30 seconds", info().stateDescription, "the app's words")
        check(scene.adjustSlider(canvas, node, AccessibilityNodeInfo.ACTION_SCROLL_FORWARD, null))
        expect("a step without a written one", 35f, "input 35.0", "change 35.0")
        requireHybridEquals("35", info().stateDescription, "words for an old value")
        val to = Bundle().apply { putFloat(AccessibilityNodeInfo.ACTION_ARGUMENT_PROGRESS_VALUE, 400f) }
        check(scene.adjustSlider(canvas, node, AccessibilityAction.ACTION_SET_PROGRESS.id, to))
        expect("a value past the end", 100f, "input 100.0", "change 100.0")
        val actions = info().actionList
        check(AccessibilityAction.ACTION_SET_PROGRESS in actions && AccessibilityAction.ACTION_SCROLL_BACKWARD in actions)
        check(AccessibilityAction.ACTION_SCROLL_FORWARD !in actions) { "nothing follows the end" }
        app(100f, FLAG_DISABLED)
        check(info().actionList.isEmpty() && !scene.adjustSlider(canvas, node, AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD, null))
    }
    Finger(canvases, 9f, range = listOf(1f, 10f, 4f)).run {
        val info = AccessibilityNodeInfo().also { scene.describeSlider(it, node) }
        check(AccessibilityAction.ACTION_SCROLL_FORWARD !in info.actionList) { "nothing follows the last step" }
    }
    finger().run {
        fun thumb(): List<Int> {
            scene.keepThumbs(canvas)
            return canvas.systemGestureExclusionRects.single().run { listOf(left, top, right, bottom) }
        }
        requireHybridEquals(listOf(40, 200, 132, 296), thumb(), "the thumb's part of the edge")
        scene.nodes.getValue(PAGE).scrollY = 110f
        requireHybridEquals(listOf(40, 0, 132, 76), thumb(), "the part of it that the page shows")
        app(2f, FLAG_DISABLED)
        scene.keepThumbs(canvas)
        check(canvas.systemGestureExclusionRects.isEmpty()) { "a disabled slider keeps no edge" }
    }
}

private fun Finger.key(code: Int): Boolean =
    (canvas.forTest("keysForTest") as View.OnKeyListener).onKey(canvas, code, KeyEvent(KeyEvent.ACTION_DOWN, code))
