package exact.android

import android.graphics.Canvas
import android.graphics.Rect
import android.text.StaticLayout
import android.view.ActionMode
import android.view.MenuItem
import android.view.MotionEvent
import java.lang.reflect.Proxy

private const val PAGE = 1
private const val NOTE = 2
private const val BUTTON = 3
private const val LINK = 4
private const val FIELD = 5

private fun range(text: String, at: Int) = checkNotNull(SelectedText.word(text, at)) { "no word at $at of $text" }

private fun ranges() {
    requireHybridEquals("note", "${range("Copy this note", 12)}", "the word under the finger")
    requireHybridEquals(null, SelectedText.word("one   two", 4), "a gap between words")
    requireHybridEquals(listOf(null, null), listOf(-1, 3).map { SelectedText.word("one", it) }, "past the ends of the text")

    val accents = "un cafe\u0301 \ud83d\ude42 noir"
    range(accents, 4).run {
        requireHybridEquals("cafe\u0301", "$this", "a word with an accent of its own")
        move(false, 10)
        requireHybridEquals("cafe\u0301 \ud83d\ude42", "$this", "an end inside a character takes all of it")
        move(false, 0)
        requireHybridEquals("c", "$this", "one character stays when the end passes the start")
        all()
        move(true, accents.length)
        requireHybridEquals("r", "$this", "and when the start passes the end")
    }
    range("one two three", 5).run {
        extend(9)
        requireHybridEquals("two t", "$this", "forwards")
        extend(1)
        requireHybridEquals("ne two", "$this", "back over the word, which stays")
        check(follow("one two") && "$this" == "ne two") { "a cut behind the selection" }
        check(follow("one two and more") && "$this" == "ne two") { "more text behind the selection" }
        check(!follow("One two and more")) { "a change of what is selected" }
    }
    range("cafe", 1).run {
        check(follow("cafe\u0301") && "$this" == "cafe\u0301") { "an accent that joins the last letter" }
        extend(0)
        requireHybridEquals("cafe\u0301", "$this", "the finger goes back over it")
    }
}

/** Drives a canvas of one pixel to the dp. The note begins at 20, 100. */
private class Reader(create: (SceneState) -> Pair<ExactCanvasView, () -> String?>) {
    val scene = SceneState()
    private var time = 0L

    init {
        val shown = listOf(
            ToggleBox(PAGE, 0, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS, listOf(NOTE, BUTTON, FIELD)),
            ToggleBox(NOTE, PAGE, listOf(20f, 100f, 200f, 40f), KIND_TEXT, FLAG_SELECTABLE),
            ToggleBox(BUTTON, PAGE, listOf(20f, 200f, 200f, 20f), flags = FLAG_PRESSABLE, children = listOf(LINK)),
            ToggleBox(LINK, BUTTON, listOf(0f, 0f, 200f, 20f), KIND_TEXT, FLAG_SELECTABLE),
            ToggleBox(FIELD, PAGE, listOf(20f, 125f, 200f, 30f), KIND_FIELD),
        )
        scene.publish(1, true, shown)
        scene.nodes.getValue(PAGE).contentHeight = 2000f
        write("Copy this note")
        write("Press this", LINK)
    }

    private val made = create(scene)
    val canvas = made.first
    val copied get() = made.second()
    val selected get() = scene.selection?.range?.toString()
    val menu get() = canvas.javaClass.getField("menuForTest").get(canvas) as ActionMode?

    fun write(text: String, id: Int = NOTE) = scene.nodes.getValue(id).run {
        this.text = text
        singleLineState = 2
        layOut(200)
    }

    fun SceneNode.layOut(width: Int) {
        cachedLayout = StaticLayout.Builder.obtain(text, 0, text.length, LabelPaint(0), width).build()
        cachedLayoutWidthPx = width
    }

    fun touch(action: Int, x: Int, y: Int) {
        time += 20
        val event = MotionEvent.obtain(1L, time, action, x.toFloat(), y.toFloat(), 0)
        check(canvas.onTouchEvent(event)) { "unhandled touch $action" }
        event.recycle()
    }

    fun down(x: Int, y: Int) = touch(MotionEvent.ACTION_DOWN, x, y)
    fun move(x: Int, y: Int) = touch(MotionEvent.ACTION_MOVE, x, y)
    fun up(x: Int, y: Int) = touch(MotionEvent.ACTION_UP, x, y)
    fun rest() = (canvas.javaClass.getField("delayedForTest").get(canvas) as Runnable?)?.run()

    fun hold(x: Int, y: Int = 110) {
        down(x, y)
        rest()
        up(x, y)
    }

    fun menuAt(): Rect {
        scene.drawHandles(canvas, Canvas())
        return Rect().also { scene.selection!!.onGetContentRect(menu!!, canvas, it) }
    }

    /** Whether the field takes a press at a place on the canvas. */
    fun field(x: Int, y: Int): Boolean {
        val root = FieldScrollLayout(canvas.context)
        val host = ExactFieldHost(
            canvas.context, "test", root, scene, canvas, { true }, null, { _, _, _, _, _, _ -> }, { _, _, _, _, _, _ -> },
            { _, _, _, _ -> }, { false },
        )
        val edit = GrowingEditText(canvas.context)
        root.addView(edit)
        edit.javaClass.getMethod("setPositionForTest", Int::class.java, Int::class.java).invoke(edit, 20, 125)
        val event = MotionEvent.obtain(1L, 1L, MotionEvent.ACTION_DOWN, x - 20f, y - 125f, 0)
        return host.FieldBinding(FIELD, edit, null).acceptDown(event)
    }

    fun choose(id: Int) {
        val item = Proxy.newProxyInstance(javaClass.classLoader, arrayOf(MenuItem::class.java)) { _, _, _ -> id }
        check(scene.selection!!.onActionItemClicked(menu!!, item as MenuItem))
    }

    fun expect(name: String, text: String?) = requireHybridEquals(text, selected, name)
}

internal fun testTextSelection(create: (SceneState) -> Pair<ExactCanvasView, () -> String?>) {
    ranges()
    fun reader(act: Reader.() -> Unit) = Reader(create).act()
    reader {
        hold(140)
        expect("a long press on a word", "note")
        requireHybridEquals(Rect(120, 100, 160, 120), menuAt(), "the menu is beside the word")
        write("Copy this note and this")
        scene.keepSelection(canvas)
        scene.nodes.getValue(PAGE).scrollY = 50f
        requireHybridEquals(Rect(120, 50, 160, 70), menuAt(), "the selection scrolls with its text")
        choose(android.R.id.copy)
        requireHybridEquals("note", copied, "the text that is copied")
        expect("nothing after the copy", null)
        check(!menu!!.javaClass.getMethod("isShown").invoke(menu).let { it as Boolean }) { "the menu stays" }
    }
    reader {
        down(140, 110)
        move(140, 140)
        rest()
        up(140, 140)
        expect("a drag before the word is selected", null)
        down(140, 110)
        up(140, 110)
        rest()
        expect("a short press", null)
        hold(67)
        expect("a long press between words", "this")
        hold(62)
        expect("nearer to the first", "Copy")
        hold(205)
        expect("a long press beside the line", null)
        hold(60, 210)
        expect("a text inside a button", null)
    }
    reader {
        down(140, 110)
        rest()
        move(70, 40)
        up(70, 40)
        expect("a long press that goes on", "this note")
        requireHybridEquals(0f, scene.nodes.getValue(PAGE).scrollY, "the page stays")
        menuAt()
        // The start hangs left of 70, 120.
        down(60, 130)
        move(10, 130)
        up(10, 130)
        expect("the first handle", "Copy this note")
        menuAt()
        down(170, 130)
        move(90, 130)
        up(90, 130)
        expect("the last handle", "Copy t")
        choose(android.R.id.selectAll)
        expect("all of the text", "Copy this note")
        down(300, 400)
        move(300, 340)
        up(300, 340)
        expect("a scroll beside it", "Copy this note")
        down(300, 400)
        up(300, 400)
        expect("a press beside it", null)
    }
    reader {
        hold(140)
        menuAt()
        check(!field(165, 130)) { "the field takes the press on a handle" }
        expect("a handle over a field", "note")
        check(field(60, 140))
        expect("a press in a field", null)
    }
    reader {
        hold(140)
        write("One")
        requireHybridEquals(Rect(0, -2, 1, -1), menuAt(), "the menu hides before the page is told")
        scene.keepSelection(canvas)
        expect("a new text", null)
        write("Copy this note")
        scene.nodes.getValue(NOTE).run {
            // The canvas draws a single line without a layout, here at the right.
            textAlign = 2
            singleLineState = 1
            singleLineWidthPx = 140f
            layOut(141)
        }
        hold(200)
        requireHybridEquals(Rect(180, 100, 220, 120), menuAt(), "a line at the end of its box")
        expect("its last word", "note")
        check(scene.endSelection(canvas))
        expect("the page leaves", null)
    }
}
