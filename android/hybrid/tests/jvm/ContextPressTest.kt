package exact.android

import android.view.MotionEvent

private const val PAGE = 1
private const val ROW = 2
private const val NAME = 3
private const val DONE = 4
private const val BACK = 5
private const val INNER = 6
private const val LOCKED = 7
private const val NOTE = 8
private const val GRIP = 9
private const val MENU = 20
private const val HISTORY = 21

private typealias Heard = (Int, Int, String) -> Unit

/** Drives a canvas of two pixels to the dp. Places are in dp. */
private class Presser(create: (SceneState, (Int) -> Unit, Heard) -> ExactCanvasView) {
    val scene = SceneState()
    val told = ArrayList<String>()
    private var time = 0L

    init {
        val acts = true to 0
        scene.publish(1, true, listOf(
            ToggleBox(PAGE, 0, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS, listOf(ROW, BACK, NOTE, GRIP)),
            ToggleBox(ROW, PAGE, listOf(20f, 100f, 300f, 80f), children = listOf(NAME, DONE, INNER, LOCKED), context = true to MENU),
            ToggleBox(NAME, ROW, listOf(0f, 0f, 100f, 20f), KIND_TEXT),
            ToggleBox(DONE, ROW, listOf(100f, 0f, 100f, 40f), KIND_BUTTON, FLAG_PRESSABLE),
            ToggleBox(INNER, ROW, listOf(200f, 0f, 100f, 40f), context = acts),
            ToggleBox(LOCKED, ROW, listOf(200f, 40f, 100f, 40f), flags = FLAG_DISABLED, context = acts),
            ToggleBox(BACK, PAGE, listOf(20f, 200f, 100f, 40f), KIND_BUTTON, FLAG_PRESSABLE, context = false to HISTORY),
            ToggleBox(NOTE, PAGE, listOf(20f, 300f, 200f, 20f), KIND_TEXT, FLAG_SELECTABLE, context = acts),
            ToggleBox(GRIP, PAGE, listOf(20f, 400f, 100f, 40f), context = acts),
        ))
        scene.nodes.getValue(PAGE).contentHeight = 2000f
        scene.nodes.getValue(GRIP).gestureSpec = "long-press(duration=0.4)"
        scene.nodes.getValue(NOTE).text = "Copy this note"
    }

    val canvas = create(scene, { told += "press $it" }, { id, kind, value -> told += "$id $kind $value" })

    /** [past] is the height of an earlier point in the same batch. */
    fun touch(action: Int, x: Int, y: Int, button: Int = 0, past: Int? = null): MotionEvent {
        time += 20
        val event = MotionEvent.obtain(1L, time, action, x * 2f, y * 2f, 0)
        event.javaClass.getMethod("setButtonForTest", Int::class.java).invoke(event, button)
        val batch = event.javaClass.getMethod("setEarlierForTest", Float::class.java, Float::class.java)
        if (past != null) batch.invoke(event, x * 2f, past * 2f)
        check(canvas.onTouchEvent(event)) { "unhandled touch $action" }
        event.recycle()
        return event
    }

    fun down(x: Int, y: Int) = touch(MotionEvent.ACTION_DOWN, x, y)
    fun move(x: Int, y: Int) = touch(MotionEvent.ACTION_MOVE, x, y)
    fun up(x: Int, y: Int) = touch(MotionEvent.ACTION_UP, x, y)
    /** Let the time of a long press pass. */
    fun rest() {
        val waiting = canvas.javaClass.getField("waitingForTest").get(canvas) as MutableList<*>
        val hold = waiting.firstOrNull { it is ContextHold } ?: return
        waiting.remove(hold)
        (hold as Runnable).run()
    }

    fun hold(x: Int, y: Int) {
        down(x, y)
        rest()
        up(x, y)
    }

    fun expect(name: String, vararg events: String) {
        requireHybridEquals(events.asList(), told.toList(), name)
        told.clear()
    }
}

internal fun testContextPresses(create: (SceneState, (Int) -> Unit, Heard) -> ExactCanvasView) = Presser(create).run {
    val button = scene.nodes.getValue(BACK)
    val wire = java.nio.ByteBuffer.allocate(5).put(0x2d).putInt(NOTE)
    wire.rewind()
    button.readInterest(wire)
    button.label = "Back"
    button.flags = button.flags or FLAG_FOCUSABLE
    fun spoken() = checkNotNull(canvas.accessibilityNodeProvider.createAccessibilityNodeInfo(BACK))
    requireHybridEquals("Copy this note", spoken().tooltipText, "the virtual button has the hint")
    button.description = "Earlier page"
    requireHybridEquals("Earlier page", spoken().tooltipText, "one explicit description wins")
    requireHybridEquals("Back", spoken().contentDescription, "the hint leaves the name alone")
    button.description = ""
    val hover = MotionEvent.obtain(0, 0, MotionEvent.ACTION_HOVER_MOVE, 60f, 420f, 0)
    canvas.hoverHint(hover)
    requireHybridEquals("Copy this note", canvas.hintAnchor?.tooltipText, "hover still works with a context menu")
    hover.recycle()
    down(30, 210)
    check(canvas.pendingHint == null)
    up(30, 210)
    expect("tap with a hint and a menu", "press $BACK")
    button.contextMenu = 0
    val tap = down(30, 210)
    check(canvas.pendingHint != null)
    up(30, 210)
    check(canvas.pendingHint == null && canvas.hintAnchor == null)
    expect("tap cancels the hint", "press $BACK")
    val aborted = down(30, 210)
    button.forgetInterest()
    checkNotNull(canvas.pendingHint).run()
    touch(MotionEvent.ACTION_CANCEL, 30, 210)
    button.hintId = NOTE
    val held = down(30, 210)
    checkNotNull(canvas.pendingHint).run()
    val lift = up(30, 210)
    val copies = tap.javaClass.getField("liveCopies")
    val retained = listOf(tap, aborted, held, lift).map(copies::getInt)
    val anchor = checkNotNull(canvas.hintAnchor)
    val point = anchor.javaClass.getField("touchForTest").get(anchor) as List<*>
    requireHybridEquals(listOf(0, 0, 0, 0) to listOf(20f, 20f), retained to point, "retained events and lift in the button")
    requireHybridEquals("Copy this note", canvas.hintAnchor?.tooltipText, "Android hides the hint of a long press")
    expect("a long press consumes the tap")
    button.contextMenu = HISTORY
    button.forgetInterest()
    check(scene.hint(button) == null)

    hold(30, 170)
    expect("a hold on a row without ink", "$ROW 18 10.0,70.0,30.0,170.0,0,0,16")
    hold(130, 110)
    expect("a hold on a button in it, which has no menu", "$ROW 18 110.0,10.0,130.0,110.0,0,0,16")
    down(130, 110)
    up(130, 110)
    expect("a tap on the button", "press $DONE")

    hold(30, 210)
    expect("a hold on a button with a menu", "$BACK 18 10.0,10.0,30.0,210.0,0,0,16")
    down(30, 210)
    up(30, 210)
    expect("a tap on it", "press $BACK")

    hold(230, 110)
    expect("the closest element", "$INNER 18 10.0,10.0,230.0,110.0,0,0,16")
    hold(230, 150)
    expect("a disabled element passes it on", "$ROW 18 210.0,50.0,230.0,150.0,0,0,16")

    down(30, 170)
    move(30, 120)
    rest()
    up(30, 120)
    expect("a scroll that began first")
    check(scene.nodes.getValue(PAGE).scrollY > 0f) { "the page did not scroll" }
    scene.nodes.getValue(PAGE).scrollY = 0f
    down(30, 170)
    rest()
    move(30, 120)
    up(30, 120)
    expect("a finger that moves on after the hold", "$ROW 18 10.0,70.0,30.0,170.0,0,0,16")
    requireHybridEquals(0f, scene.nodes.getValue(PAGE).scrollY, "the page stays")
    down(30, 170)
    touch(MotionEvent.ACTION_MOVE, 30, 170, past = 120)
    rest()
    up(30, 170)
    expect("a finger that leaves and returns in one batch")
    down(30, 170)
    touch(MotionEvent.ACTION_POINTER_DOWN, 30, 170)
    rest()
    up(30, 170)
    expect("a second finger")
    down(30, 170)
    touch(MotionEvent.ACTION_CANCEL, 30, 170)
    rest()
    expect("a touch that the system takes away")

    hold(30, 410)
    expect("an element with a long press of its own")
    down(30, 310)
    check(scene.contextHold == null) { "selectable text keeps its long press" }
    up(30, 310)
    touch(MotionEvent.ACTION_DOWN, 30, 310, MotionEvent.BUTTON_SECONDARY)
    expect("a right click on it, which does not wait", "$NOTE 18 10.0,10.0,30.0,310.0,0,2,0")
    move(30, 200)
    up(30, 200)
    expect("the rest of the click")

    check(canvas.askContext(scene.nodes.getValue(BACK)))
    expect("a screen reader", "$BACK 18 50.0,20.0,70.0,220.0,0,0,16")
    check(!canvas.askContext(scene.nodes.getValue(LOCKED))) { "a disabled element" }
    scene.nodes[HISTORY] = SceneNode(HISTORY).apply { label = "History" }
    val names = listOf(BACK, ROW).map { scene.contextName(scene.nodes.getValue(it)) }
    requireHybridEquals(listOf("History", null), names, "what a screen reader calls the long press")
}
