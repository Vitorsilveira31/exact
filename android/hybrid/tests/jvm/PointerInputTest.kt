package exact.android

import android.text.StaticLayout
import android.view.MotionEvent

private const val PAGE = 1
private const val CARD = 2
private const val TALK = 3
private const val DONE = 4
private const val LOCKED = 5
private const val PAD = 6
private const val LEVEL = 7
private const val NOTE = 8
private const val MORE = 9
private const val WORDS = 10

private const val DOWN = 25
private const val MOVE = 26
private const val UP = 27
private const val CANCEL = 69
private const val PAN = 29
private const val CONTEXTMENU = 18
private const val INPUT = 19
private const val CHANGE = 20

private typealias PointerReport = (Int, Int, String) -> Unit

/** Drives a canvas of two pixels to the dp. Places are in dp. */
private class PointerRig(create: (SceneState, (Int) -> Unit, PointerReport) -> ExactCanvasView) {
    val scene = SceneState()
    val told = ArrayList<String>()
    private var time = 0L
    private var revision = 0L

    init {
        show()
    }

    val canvas = create(scene, { told += "press $it" }) { id, kind, value ->
        if (kind in listOf(DOWN, MOVE, UP, CANCEL, PAN, CONTEXTMENU, INPUT, CHANGE)) told += "$id $kind $value"
    }

    fun show(talk: Int = FLAG_PRESSABLE, card: Boolean = true) {
        val cards = listOfNotNull(CARD.takeIf { card }, PAD, LEVEL, NOTE, MORE)
        scene.publish(++revision, true, listOfNotNull(
            ToggleBox(PAGE, 0, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS, cards),
            ToggleBox(CARD, PAGE, listOf(0f, 100f, 400f, 100f), children = listOf(TALK, DONE, LOCKED), pointer = false).takeIf { card },
            ToggleBox(TALK, CARD, listOf(20f, 10f, 200f, 80f), KIND_BUTTON, talk, pointer = true).takeIf { card },
            ToggleBox(DONE, CARD, listOf(230f, 10f, 70f, 80f), KIND_BUTTON, FLAG_PRESSABLE).takeIf { card },
            ToggleBox(LOCKED, CARD, listOf(310f, 10f, 70f, 80f), KIND_BUTTON, FLAG_DISABLED, pointer = true).takeIf { card },
            ToggleBox(PAD, PAGE, listOf(20f, 300f, 200f, 80f), pointer = true),
            ToggleBox(LEVEL, PAGE, listOf(20f, 400f, 104f, 48f), KIND_RANGE, pointer = false, range = listOf(2f, 0f, 10f, 1f)),
            ToggleBox(NOTE, PAGE, listOf(20f, 500f, 200f, 20f), children = listOf(WORDS), pointer = true),
            ToggleBox(WORDS, NOTE, listOf(0f, 0f, 200f, 20f), KIND_TEXT, FLAG_SELECTABLE),
            ToggleBox(MORE, PAGE, listOf(20f, 560f, 200f, 40f), KIND_BUTTON, FLAG_PRESSABLE, context = true to 0, pointer = true),
        ))
        scene.nodes.getValue(PAGE).contentHeight = 2000f
        scene.nodes.getValue(PAD).motion = CanvasMotion(0, 0, 1, 0f, 0f, 1f, null)
        scene.nodes.getValue(WORDS).run {
            text = "Copy this note"
            singleLineState = 2
            cachedLayout = StaticLayout.Builder.obtain(text, 0, text.length, LabelPaint(0), 400).build()
            cachedLayoutWidthPx = 400
        }
    }

    /** The app published while a finger was down. */
    fun update(talk: Int = FLAG_PRESSABLE, card: Boolean = true) {
        show(talk, card)
        canvas.onSceneUpdated()
    }

    private fun MotionEvent.set(name: String, vararg values: Pair<Class<*>, Any>) {
        javaClass.getMethod(name, *values.map { it.first }.toTypedArray()).invoke(this, *values.map { it.second }.toTypedArray())
    }

    private val int = Int::class.java
    private val float = Float::class.java

    /** [second] is the place of a finger with the id 1. [first] is the id of the finger at [x], [y]. */
    fun touch(
        action: Int, x: Int, y: Int, first: Int = 0, second: Pair<Int, Int>? = null, button: Int = 0,
        flags: Int = 0, pen: Float? = null, keys: Int = 0,
    ) {
        time += 20
        val event = MotionEvent.obtain(1L, time, action, x * 2f, y * 2f, keys)
        event.set("setPointerIdForTest", int to first)
        if (second != null) event.set("setSecondForTest", int to 1, float to second.first * 2f, float to second.second * 2f)
        event.set("setButtonForTest", int to button)
        event.set("setFlagsForTest", int to flags)
        if (pen != null) event.set("setToolForTest", int to MotionEvent.TOOL_TYPE_STYLUS, float to pen)
        check(canvas.onTouchEvent(event) || action != MotionEvent.ACTION_DOWN) { "the canvas left a touch to others" }
        event.recycle()
    }

    fun down(x: Int, y: Int) = touch(MotionEvent.ACTION_DOWN, x, y)
    fun move(x: Int, y: Int) = touch(MotionEvent.ACTION_MOVE, x, y)
    fun up(x: Int, y: Int) = touch(MotionEvent.ACTION_UP, x, y)

    /** Let the time of a long press pass. */
    fun rest() {
        val waiting = canvas.javaClass.getField("waitingForTest").get(canvas) as MutableList<*>
        val hold = checkNotNull(waiting.firstOrNull { it is ContextHold || it is TextSelection }) { "nothing waits for a long press" }
        waiting.remove(hold)
        (hold as Runnable).run()
    }

    fun expect(name: String, vararg events: String) {
        requireHybridEquals(events.asList(), told.toList(), name)
        told.clear()
    }

    val scrolled get() = scene.nodes.getValue(PAGE).scrollY
}

internal fun testPointerInput(create: (SceneState, (Int) -> Unit, PointerReport) -> ExactCanvasView) = PointerRig(create).run {
    val held = "$TALK $DOWN 20.0,20.0,40.0,130.0,0.5,1,16"
    val taken = "$TALK $CANCEL 20.0,20.0,40.0,130.0,0,0,16"
    holds(held)
    fingers(held)
    interruptions(held, taken)
    longPresses()
    targets()
    tools()
}

private fun PointerRig.holds(held: String) {
    down(40, 130)
    move(41, 130)
    move(41, 130)
    up(42, 131)
    expect(
        "hold and release, and one report for a place", held, "$TALK $MOVE 21.0,20.0,41.0,130.0,0.5,1,16",
        "$TALK $UP 22.0,21.0,42.0,131.0,0,0,16", "press $TALK",
    )
    down(40, 130)
    move(300, 130)
    up(300, 130)
    val along = "$TALK $MOVE 280.0,20.0,300.0,130.0,0.5,1,16"
    expect("the page takes a sideways finger too", held, along, "$TALK $CANCEL 280.0,20.0,300.0,130.0,0,0,16")
    scene.nodes.getValue(TALK).motion = CanvasMotion(0, 0, 3, 0f, 0f, 1f, null)
    down(40, 130)
    move(300, 130)
    up(300, 130)
    expect("touch-action=\"pan-y\"", held, along, "$TALK $UP 280.0,20.0,300.0,130.0,0,0,16")

    down(40, 130)
    move(40, 100)
    check(scrolled > 0f) { "the page did not scroll" }
    move(40, 90)
    up(40, 90)
    expect(
        "hold and scroll", held, "$TALK $MOVE 20.0,-10.0,40.0,100.0,0.5,1,16", "$TALK $CANCEL 20.0,-10.0,40.0,100.0,0,0,16",
    )
    scene.nodes.getValue(PAGE).scrollY = 0f

    // As in a browser, a drag that the app declares shares the finger.
    show()
    scene.nodes.getValue(CARD).motion = CanvasMotion(0, 0, 4, 0f, 0f, 1f, null)
    down(40, 130)
    move(300, 130)
    up(300, 130)
    expect("a pan around it", held, along, "$CARD $PAN 260.0,0.0", "$TALK $UP 280.0,20.0,300.0,130.0,0,0,16")
    show()
}

private fun PointerRig.fingers(held: String) {
    down(40, 130)
    touch(MotionEvent.ACTION_POINTER_DOWN or (1 shl 8), 40, 130, second = 260 to 130)
    touch(MotionEvent.ACTION_MOVE, 40, 130, second = 262 to 130)
    touch(MotionEvent.ACTION_POINTER_UP, 40, 130, second = 262 to 130)
    touch(MotionEvent.ACTION_MOVE, 264, 130, first = 1)
    touch(MotionEvent.ACTION_UP, 264, 130, first = 1)
    expect("two fingers, the first lifted first", held, "$TALK $UP 20.0,20.0,40.0,130.0,0,0,16")

    down(40, 130)
    touch(MotionEvent.ACTION_POINTER_DOWN or (1 shl 8), 40, 130, second = 260 to 130)
    touch(MotionEvent.ACTION_POINTER_UP or (1 shl 8), 40, 130, second = 260 to 130)
    expect("the second finger lifts", held)
    touch(MotionEvent.ACTION_UP, 40, 130)
    expect("and then the first", "$TALK $UP 20.0,20.0,40.0,130.0,0,0,16", "press $TALK")

    down(40, 130)
    touch(MotionEvent.ACTION_POINTER_DOWN or (1 shl 8), 40, 130, second = 260 to 130)
    touch(MotionEvent.ACTION_POINTER_UP, 40, 130, second = 260 to 130, flags = MotionEvent.FLAG_CANCELED)
    touch(MotionEvent.ACTION_UP, 260, 130, first = 1)
    expect("a palm", held, "$TALK $CANCEL 20.0,20.0,40.0,130.0,0,0,16")
}

private fun PointerRig.interruptions(held: String, taken: String) {
    fun interrupt(name: String, vararg end: String = arrayOf(held, taken), by: () -> Unit) {
        down(40, 130)
        by()
        up(40, 130)
        expect(name, *end)
    }
    interrupt("a sheet") { canvas.onSurfaceActivityChanged(false) }
    interrupt("a window that goes away") {
        ExactCanvasView::class.java.getDeclaredMethod("onWindowVisibilityChanged", Int::class.java)
            .apply { isAccessible = true }.invoke(canvas, android.view.View.GONE)
    }
    interrupt("the system") { touch(MotionEvent.ACTION_CANCEL, 40, 130) }
    interrupt("the back gesture") { canvas.cancelActiveInteractionForPredictiveBack() }
    interrupt("an element that the app disables") { update(FLAG_DISABLED) }
    show()
    interrupt("an element that another page covers") { update(FLAG_PRESSABLE or FLAG_COVERED) }
    show()
    interrupt("an element that leaves", held) { update(card = false) }
    show()
    interrupt("an update that changes nothing", held, "$TALK $UP 20.0,20.0,40.0,130.0,0,0,16", "press $TALK") { update() }
    val moved = "$TALK $MOVE 21.0,20.0,41.0,130.0,0.5,1,16"
    interrupt("a move after a whole scene", held, moved, "$TALK $UP 20.0,20.0,40.0,130.0,0,0,16", "press $TALK") {
        update()
        move(41, 130)
    }
}

/** The hold ends when the long press takes the touch, not when the finger next moves or lifts. */
private fun PointerRig.longPresses() {
    down(40, 510)
    rest()
    expect("a long press that selects text in it", "$NOTE $DOWN 20.0,10.0,40.0,510.0,0.5,1,16", "$NOTE $CANCEL 20.0,10.0,40.0,510.0,0,0,16")
    requireHybridEquals("Copy", scene.selection?.range?.toString(), "the selected word")
    move(60, 510)
    up(60, 510)
    expect("the rest of that touch")
    scene.endSelection(canvas)

    down(40, 580)
    rest()
    expect(
        "a long press that asks for a menu", "$MORE $DOWN 20.0,20.0,40.0,580.0,0.5,1,16",
        "$MORE $CANCEL 20.0,20.0,40.0,580.0,0,0,16", "$MORE $CONTEXTMENU 20.0,20.0,40.0,580.0,0,0,16",
    )
    move(60, 580)
    up(60, 580)
    expect("the rest of that press")
}

private fun PointerRig.targets() {
    down(250, 130)
    up(250, 130)
    expect("a button in an element that listens", "$CARD $DOWN 250.0,30.0,250.0,130.0,0.5,1,16", "$CARD $UP 250.0,30.0,250.0,130.0,0,0,16", "press $DONE")
    down(330, 130)
    move(332, 130)
    up(332, 130)
    expect("a disabled element passes it on, and nothing hears the moves", "$CARD $DOWN 330.0,30.0,330.0,130.0,0.5,1,16", "$CARD $UP 332.0,30.0,332.0,130.0,0,0,16")

    down(40, 330)
    move(40, 230)
    up(40, 230)
    expect(
        "touch-action=\"none\"", "$PAD $DOWN 20.0,30.0,40.0,330.0,0.5,1,16", "$PAD $MOVE 20.0,-70.0,40.0,230.0,0.5,1,16",
        "$PAD $UP 20.0,-70.0,40.0,230.0,0,0,16",
    )
    requireHybridEquals(0f, scrolled, "the page stays")

    down(42, 424)
    move(82, 424)
    up(82, 424)
    expect(
        "a slider", "$LEVEL $DOWN 22.0,24.0,42.0,424.0,0.5,1,16", "$LEVEL $INPUT 6.0",
        "$LEVEL $UP 62.0,24.0,82.0,424.0,0,0,16", "$LEVEL $CHANGE 6.0",
    )
}

private fun PointerRig.tools() {
    touch(MotionEvent.ACTION_DOWN, 40, 130, pen = 0.25f, keys = android.view.KeyEvent.META_SHIFT_ON)
    touch(MotionEvent.ACTION_MOVE, 41, 130, pen = 1.5f)
    touch(MotionEvent.ACTION_CANCEL, 41, 130, pen = 0f)
    expect(
        "a pen", "$TALK $DOWN 20.0,20.0,40.0,130.0,0.25,1,33", "$TALK $MOVE 21.0,20.0,41.0,130.0,1.0,1,32",
        "$TALK $CANCEL 21.0,20.0,41.0,130.0,0,0,32",
    )
    touch(MotionEvent.ACTION_DOWN, 40, 130, button = MotionEvent.BUTTON_PRIMARY)
    touch(MotionEvent.ACTION_UP, 40, 130, button = MotionEvent.BUTTON_PRIMARY)
    expect("a mouse", "$TALK $DOWN 20.0,20.0,40.0,130.0,0.5,1,0", "$TALK $UP 20.0,20.0,40.0,130.0,0,0,0", "press $TALK")
    touch(MotionEvent.ACTION_DOWN, 40, 130, button = MotionEvent.BUTTON_TERTIARY)
    touch(MotionEvent.ACTION_CANCEL, 40, 130, button = MotionEvent.BUTTON_TERTIARY)
    expect("its other button")
}
