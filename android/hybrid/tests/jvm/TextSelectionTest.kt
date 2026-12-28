package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Rect
import android.graphics.fonts.Font
import android.os.Bundle
import android.text.StaticLayout
import android.view.ActionMode
import android.view.MenuItem
import android.view.MotionEvent
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import java.lang.reflect.Proxy
import kotlin.math.abs

private const val PAGE = 1
private const val NOTE = 2
private const val BUTTON = 3
private const val LINK = 4
private const val FIELD = 5
private const val PARAGRAPH = 6
private const val GUIDE = 8

/** A canvas with its clipboard, the presses that it sent, what a screen reader hears and what the app hears of a selection. */
internal class SelectionDesk(
    val canvas: ExactCanvasView, val copied: () -> String?, val presses: List<Int>, val events: MutableList<AccessibilityEvent>,
    val reports: MutableList<String>,
)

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
private class Reader(create: (SceneState) -> SelectionDesk) {
    val scene = SceneState()
    private var time = 0L

    init {
        val shown = listOf(
            ToggleBox(PAGE, 0, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS, listOf(NOTE, BUTTON, FIELD, PARAGRAPH)),
            ToggleBox(NOTE, PAGE, listOf(20f, 100f, 200f, 40f), KIND_TEXT, FLAG_SELECTABLE),
            ToggleBox(BUTTON, PAGE, listOf(20f, 200f, 200f, 20f), flags = FLAG_PRESSABLE, children = listOf(LINK)),
            ToggleBox(LINK, BUTTON, listOf(0f, 0f, 200f, 20f), KIND_TEXT, FLAG_SELECTABLE),
            ToggleBox(FIELD, PAGE, listOf(20f, 125f, 200f, 30f), KIND_FIELD),
            ToggleBox(PARAGRAPH, PAGE, listOf(20f, 300f, 200f, 40f), KIND_TEXT, FLAG_SELECTABLE, listOf(7, GUIDE, 9)),
            ToggleBox(7, PARAGRAPH, listOf(0f, 0f, 0f, 0f), KIND_TEXT),
            ToggleBox(GUIDE, PARAGRAPH, listOf(0f, 0f, 0f, 0f), KIND_TEXT, FLAG_PRESSABLE),
            ToggleBox(9, PARAGRAPH, listOf(0f, 0f, 0f, 0f), KIND_TEXT),
        )
        scene.publish(1, true, shown)
        scene.nodes.getValue(PAGE).contentHeight = 2000f
        write("Copy this note")
        write("Press this", LINK)
        for ((id, words) in listOf(7 to "Read ", GUIDE to "the guide", 9 to " now")) scene.nodes.getValue(id).text = words
    }

    val made = create(scene)
    val canvas = made.canvas
    val copied get() = made.copied()
    val presses get() = made.presses

    /** What the app heard of selections since the last time. */
    fun reports() = made.reports.map { it.replace(".0", "") }.also { made.reports.clear() }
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

    /** The place that the menu keeps free, without the handles of 40 pixels below the text. */
    fun menuAt(): Rect {
        scene.drawHandles(canvas, Canvas())
        return Rect().also {
            scene.selection!!.onGetContentRect(menu!!, canvas, it)
            if (it.bottom > 0) it.bottom -= 40
        }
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

    /** The boxes that the canvas paints behind the letters of a text. */
    fun highlights(id: Int, shaped: Boolean): List<Rect> {
        val boxes = mutableListOf<Rect>()
        val ink = object : Canvas() {
            override fun drawPath(path: Path, paint: Paint) {
                val box = android.graphics.RectF().also { path.computeBounds(it, true) }
                boxes.add(Rect().also(box::roundOut))
            }
        }
        scene.drawHighlight(canvas, ink, scene.nodes.getValue(id), shaped)
        return boxes
    }

    fun info(id: Int = NOTE): AccessibilityNodeInfo = canvas.accessibilityNodeProvider.createAccessibilityNodeInfo(id)!!
    fun spoken(id: Int = NOTE) = info(id).let { it.textSelectionStart to it.textSelectionEnd }
    fun offered(id: Int = NOTE) = info(id).actionList.map { it.id }.filter { it in TEXT_ACTIONS }

    fun ask(action: Int, id: Int = NOTE, arguments: Bundle.() -> Unit = {}): Boolean {
        made.events.clear()
        return canvas.accessibilityNodeProvider.performAction(id, action, Bundle().apply(arguments))
    }

    fun step(action: Int, by: Int, extend: Boolean = true, id: Int = NOTE) = ask(action, id) {
        putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_MOVEMENT_GRANULARITY_INT, by)
        putBoolean(AccessibilityNodeInfo.ACTION_ARGUMENT_EXTEND_SELECTION_BOOLEAN, extend)
    }

    fun set(from: Int, to: Int, id: Int = NOTE) = ask(AccessibilityNodeInfo.ACTION_SET_SELECTION, id) {
        putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, from)
        putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, to)
    }

    fun heard(type: Int) = made.events.filter { it.eventType == type }.map { it.fromIndex to it.toIndex }

    fun expect(name: String, text: String?) = requireHybridEquals(text, selected, name)
}

private const val NEXT = AccessibilityNodeInfo.ACTION_NEXT_AT_MOVEMENT_GRANULARITY
private const val PREVIOUS = AccessibilityNodeInfo.ACTION_PREVIOUS_AT_MOVEMENT_GRANULARITY
private const val SET = AccessibilityNodeInfo.ACTION_SET_SELECTION
private const val COPY = AccessibilityNodeInfo.ACTION_COPY
private const val CHARACTER = AccessibilityNodeInfo.MOVEMENT_GRANULARITY_CHARACTER
private const val WORD = AccessibilityNodeInfo.MOVEMENT_GRANULARITY_WORD
private val TEXT_ACTIONS = listOf(SET, NEXT, PREVIOUS, COPY)

/** What the canvas paints for a paragraph with a background behind its link, without what is transparent. */
private fun Reader.layers(): List<String> {
    val paragraph = scene.nodes.getValue(PARAGRAPH)
    val layers = mutableListOf<String>()
    fun add(layer: String, paint: Paint) {
        if (paint.color ushr 24 != 0 && layer !in layers) layers.add(layer)
    }
    val target = object : Canvas() {
        override fun drawRect(left: Float, top: Float, right: Float, bottom: Float, paint: Paint) = add("ground ${left.toInt()}", paint)
        override fun drawPath(path: Path, paint: Paint) = add("highlight", paint)
        override fun drawText(text: String, x: Float, y: Float, paint: Paint) = add("letters", paint)
        override fun drawGlyphs(ids: IntArray, from: Int, places: FloatArray, at: Int, count: Int, font: Font, paint: Paint) =
            add("letters", paint)
    }
    canvas.drawNodeBody(target, paragraph, paragraph.width, paragraph.height, childrenCanCache = false)
    return layers
}

/** The highlight covers the background of a run, and the letters stand on both. */
private fun Reader.layered(shaped: Boolean) {
    scene.nodes.getValue(PARAGRAPH).run {
        textFlags = 16
        textColor = 0xff000000.toInt()
    }
    scene.nodes.getValue(GUIDE).bgColor = 0xffffff00.toInt()
    if (shaped) {
        val words = "Read the guide now"
        shape(words, words.indices.map { Glyph(it, it + 1, it * 10, 10) }, id = PARAGRAPH, drawn = true)
        val fonts = checkNotNull(scene.tier2.field("renderer")).field("fontCache")
        @Suppress("UNCHECKED_CAST")
        (fonts as MutableMap<String, Any?>)["sans-serif"] = unsafe.allocateInstance(Font::class.java)
    }
    requireHybridEquals(listOf("ground 50", "letters"), layers().sorted(), "no selection")
    hold(140, 310)
    expect("a word on a background", "guide")
    requireHybridEquals(listOf("ground 50", "highlight", "letters"), layers(), "the highlight between background and letters")
    check(scene.endSelection(canvas))
    requireHybridEquals(listOf("ground 50", "letters"), layers().sorted(), "the selection is gone")
}

/** A paragraph with a link among its runs. */
private fun Reader.runs() {
    val paragraph = scene.nodes.getValue(PARAGRAPH)
    canvas.primitives.drawParagraph(null, scene, paragraph, 200f, 0)
    down(140, 310)
    up(140, 310)
    requireHybridEquals(listOf(GUIDE), presses, "a tap opens the link")
    expect("a tap", null)
    hold(140, 310)
    expect("a long press on the link", "guide")
    requireHybridEquals(listOf(GUIDE), presses, "a long press does not open it")
    requireHybridEquals(Rect(110, 300, 160, 320), menuAt(), "the menu is beside the word")
    requireHybridEquals(listOf(Rect(90, 0, 140, 20)), highlights(PARAGRAPH, shaped = false), "the highlight is behind it")
    choose(android.R.id.selectAll)
    choose(android.R.id.copy)
    requireHybridEquals("Read the guide now", copied, "the text of all runs")
    hold(35, 310)
    expect("a long press beside the link", "Read")
    scene.nodes.getValue(9).text = " now and later"
    scene.keepSelection(canvas)
    expect("a longer last run", "Read")
    scene.nodes.getValue(7).text = "See "
    scene.keepSelection(canvas)
    expect("another first run", null)
}

private fun Reader.screenReader() {
    requireHybridEquals(listOf(SET, NEXT, PREVIOUS), offered(), "the actions of a selectable text")
    requireHybridEquals(CHARACTER or WORD, info().movementGranularities, "its steps")
    requireHybridEquals(-1 to -1, spoken(), "no selection")
    check(step(NEXT, WORD))
    expect("the first word", "Copy")
    val selected = AccessibilityEvent.TYPE_VIEW_TEXT_SELECTION_CHANGED
    val read = AccessibilityEvent.TYPE_VIEW_TEXT_TRAVERSED_AT_MOVEMENT_GRANULARITY
    requireHybridEquals(listOf(0 to 4), heard(selected), "the new selection")
    requireHybridEquals(listOf(0 to 4), heard(read), "the word to read")
    check(step(NEXT, CHARACTER))
    requireHybridEquals(0 to 5, spoken(), "one character more")
    requireHybridEquals(listOf(4 to 5), heard(read), "the character to read")
    check(step(PREVIOUS, WORD))
    expect("back over the word", null)
    requireHybridEquals(0 to 0, spoken(), "the caret stays")
    check(!step(PREVIOUS, CHARACTER)) { "a step before the text" }
    check(step(NEXT, WORD, extend = false))
    expect("a step without a selection", null)
    requireHybridEquals(4 to 4, spoken(), "the caret moves")
    check(!step(NEXT, AccessibilityNodeInfo.MOVEMENT_GRANULARITY_PAGE)) { "a step that is not offered" }

    check(set(5, 14))
    expect("a range", "this note")
    requireHybridEquals(listOf(5 to 14), heard(selected), "its event")
    requireHybridEquals(TEXT_ACTIONS, offered(), "a selection can be copied")
    check(!set(5, 15) && !set(6, 5)) { "a range outside the text" }
    requireHybridEquals(listOf(Rect(50, 0, 140, 20)), highlights(NOTE, shaped = false), "the same highlight")
    check(ask(COPY))
    requireHybridEquals("this note", copied, "the text that is copied")
    expect("nothing after the copy", null)
    check(!ask(COPY)) { "a copy without a selection" }

    check(set(14, 14) && step(PREVIOUS, WORD) && step(PREVIOUS, WORD))
    requireHybridEquals(14 to 5, spoken(), "backwards")
    check(step(NEXT, WORD))
    expect("and forwards again", " note")
    hold(140)
    requireHybridEquals(10 to 14, spoken(), "a finger changes the same selection")
    check(set(-1, -1))
    expect("no range", null)

    check(step(NEXT, WORD, id = PARAGRAPH))
    expect("a word of a run", "Read")
    val runs = AccessibilityNodeInfo.ACTION_SET_SELECTION
    check(runs in offered(PARAGRAPH))
    scene.nodes.getValue(9).flags = FLAG_AX_HIDDEN
    requireHybridEquals(emptyList<Int>(), offered(PARAGRAPH), "a hidden run leaves other offsets")
    scene.nodes.getValue(NOTE).flags = 0
    requireHybridEquals(emptyList<Int>(), offered(), "another text")
}

/** A glyph for the bytes from [start] to [end], at [x]. */
private class Glyph(val start: Int, val end: Int, val x: Int, val width: Int = 8)

/** Give the note glyphs of its own, in lines of 20 px. Without [drawn], they show only their backgrounds. */
private fun Reader.shape(text: String, vararg lines: List<Glyph>, id: Int = NOTE, drawn: Boolean = false, pitch: Float = 20f) {
    fun of(glyphs: List<Glyph>, value: (Glyph) -> Int) = IntArray(glyphs.size) { value(glyphs[it]) }
    val shown = lines.mapIndexed { at, glyphs ->
        ExglWire.DecodedLine(
            0f, at * pitch, 16f, glyphs.maxOfOrNull { it.x + it.width }?.toFloat() ?: 0f, 20f,
            listOf(
                ExglWire.GlyphRun(
                    0, 16f.toBits(), 0, 0, if (drawn) of(glyphs, Glyph::start) else intArrayOf(),
                    glyphs.flatMap { listOf(it.x.toFloat(), 0f) }.toFloatArray(), FloatArray(glyphs.size) { glyphs[it].width.toFloat() },
                    of(glyphs, Glyph::start), of(glyphs, Glyph::end),
                ),
            ),
        )
    }
    @Suppress("UNCHECKED_CAST")
    val docs = scene.tier2.field("nodeDocs") as HashMap<Int, ExglWire.DecodedDocument>
    docs[id] = ExglWire.DecodedDocument(3, shown, text, false)
}

private fun Any.field(name: String): Any? = javaClass.getDeclaredField(name).apply { isAccessible = true }.get(this)

/** Glyphs of 8 px to the letter, where the platform's are 10 px wide. */
internal fun testShapedSelection(create: (SceneState) -> SelectionDesk, shaped: Boolean) {
    fun reader(act: Reader.() -> Unit) = Reader(create).act()
    reader { shapedWords(shaped) }
    if (!shaped) return
    reader { layered(shaped = true) }
    reader { ligatures() }
    reader { breaks() }
    reader { accents() }
    reader { shapedReports() }
    reader {
        scene.nodes.getValue(NOTE).height = 50f
        write("ab")
        shape("ab", listOf(Glyph(0, 1, 0)), listOf(Glyph(1, 2, 0)), pitch = 30f)
        check(set(0, 2))
        requireHybridEquals(listOf("2 0 2 none change 20 100 8 20 20 130 8 20\nab"), reports(), "a gap between lines")
    }
}

private fun Reader.shapedWords(shaped: Boolean) {
    // Two lines: "é ab", then four Hebrew letters that read from the right.
    val text = "\u00e9 ab \u05e9\u05dc\u05d5\u05dd"
    write(text)
    shape(
        text, listOf(Glyph(0, 2, 0), Glyph(2, 3, 8), Glyph(3, 4, 16), Glyph(4, 5, 24)),
        listOf(Glyph(12, 14, 0), Glyph(10, 12, 8), Glyph(8, 10, 16), Glyph(6, 8, 24)),
    )
    hold(41)
    expect("a word", "ab")
    if (!shaped) {
        requireHybridEquals(Rect(40, 100, 60, 120), menuAt(), "the platform's own glyphs")
        requireHybridEquals(emptyList<Rect>(), highlights(NOTE, shaped = true), "no other highlight")
        return
    }
    requireHybridEquals(Rect(36, 100, 52, 120), menuAt(), "the word's glyphs")
    requireHybridEquals(listOf(Rect(16, 0, 32, 20)), highlights(NOTE, shaped = true), "the highlight is behind them")
    hold(120)
    expect("a press beside the line", null)
    hold(41)
    menuAt()
    // The end hangs right of 52, 120.
    down(60, 130)
    move(14, 130)
    up(14, 130)
    expect("one character stays", "a")
    down(300, 400)
    up(300, 400)
    hold(50, 123)
    expect("a word from the right", "\u05e9\u05dc\u05d5\u05dd")
    requireHybridEquals(Rect(20, 120, 52, 140), menuAt(), "its glyphs")
    // Its end is at the left, and hangs left of 20, 140.
    down(5, 150)
    move(15, 150)
    up(15, 150)
    expect("the end moves to the right", "\u05e9\u05dc\u05d5")
    menuAt()
    // Its start is at the right.
    down(62, 150)
    move(30, 130)
    up(30, 130)
    expect("the start goes up a line", "\u00e9 ab \u05e9\u05dc\u05d5")
}

/** Several letters in one glyph share its width. */
private fun Reader.ligatures() {
    fun part(from: Int, to: Int): Rect {
        check(set(from, to))
        requireHybridEquals(1, highlights(NOTE, shaped = true).size, "one box for $from to $to")
        check(menuAt().top == 100) { "the menu stays on the screen" }
        return highlights(NOTE, shaped = true).single()
    }
    write("find")
    shape("find", listOf(Glyph(0, 2, 0, 16), Glyph(2, 3, 16), Glyph(3, 4, 24)))
    requireHybridEquals(Rect(8, 0, 16, 20), part(1, 2), "the second letter")
    requireHybridEquals(Rect(0, 0, 8, 20), part(0, 1), "the first letter")
    requireHybridEquals(Rect(8, 0, 32, 20), part(1, 4), "from the second letter on")
    check(set(0, 4))
    menuAt()
    // The start hangs left of 20, 120.
    down(10, 130)
    move(18, 130)
    up(18, 130)
    expect("a handle inside the glyph", "ind")
    write("\u0644\u0627")
    shape("\u0644\u0627", listOf(Glyph(0, 4, 0, 16)))
    requireHybridEquals(Rect(8, 0, 16, 20), part(0, 1), "the first letter from the right")
    requireHybridEquals(Rect(0, 0, 8, 20), part(1, 2), "the second letter from the right")
}

/** A line break at the start and at the end of a line has no glyph. */
private fun Reader.breaks() {
    write("\nab\n")
    shape("\nab\n", listOf(), listOf(Glyph(1, 2, 0), Glyph(2, 3, 8)))
    hold(24, 123)
    expect("the first word", "ab")
    choose(android.R.id.selectAll)
    menuAt()
    // The start hangs left of 20, 140.
    down(10, 150)
    move(18, 150)
    up(18, 150)
    expect("the start is at the first letter", "b\n")
    check(set(3, 4))
    requireHybridEquals(Rect(35, 120, 37, 140), menuAt(), "a line break alone keeps the menu beside it")
}

/** The app hears the boxes of the lines that Exact shaped. An empty line has none. */
private fun Reader.shapedReports() {
    scene.nodes.getValue(NOTE).height = 60f
    write("ab\n\ncd")
    shape("ab\n\ncd", listOf(Glyph(0, 1, 0), Glyph(1, 2, 8)), listOf(), listOf(Glyph(4, 5, 0), Glyph(5, 6, 8)))
    check(set(0, 5))
    requireHybridEquals(listOf("2 0 5 none change 20 100 16 20 20 140 8 20\nab\n\nc"), reports(), "two lines around an empty one")
    check(set(2, 3))
    requireHybridEquals("2 2 3 none change 35 100 1 20\n\n", reports().last(), "a line break alone")
}

/** The accent is drawn left of the letter that it marks, and has no width. */
private fun Reader.accents() {
    write("ae\u0301x")
    shape("ae\u0301x", listOf(Glyph(0, 1, 0), Glyph(1, 4, 8), Glyph(1, 4, 2, 0), Glyph(4, 5, 16)))
    check(set(1, 4))
    requireHybridEquals(Rect(28, 100, 44, 120), menuAt(), "the letter with its accent")
    // The start hangs left of 28, 120.
    down(18, 130)
    move(24, 130)
    up(24, 130)
    expect("the handle was at the letter", "x")
}

/** The app hears each new range of a paragraph once, with the text that a copy gives. */
private fun Reader.reported() {
    val words = "Read the \ud83d\ude42 now"
    scene.nodes.getValue(GUIDE).text = "the \ud83d\ude42"
    canvas.primitives.drawParagraph(null, scene, scene.nodes.getValue(PARAGRAPH), 200f, 0)
    hold(30, 310)
    requireHybridEquals(listOf("6 0 4 none change 20 300 40 20\nRead"), reports(), "a word")
    menuAt()
    down(65, 330)
    move(125, 330)
    val moved = scene.selection!!.range!!
    requireHybridEquals(words.substring(0, 11), "$moved", "the end takes all of the emoji")
    requireHybridEquals(listOf("6 0 11 none change 20 300 110 20\n$moved"), reports(), "a range over two runs")
    made.events.clear()
    move(126, 330)
    up(126, 330)
    requireHybridEquals(emptyList<String>(), reports(), "the same range again")
    requireHybridEquals(0, made.events.size, "a screen reader hears no more either")
    choose(android.R.id.copy)
    requireHybridEquals(words.substring(0, 11), copied, "the copy")
    requireHybridEquals(listOf("6 0 0 none change\n"), reports(), "nothing is selected")
    check(set(5, 14, PARAGRAPH))
    requireHybridEquals(listOf("6 5 14 none change 70 300 90 20\n${words.substring(5, 14)}"), reports(), "a screen reader selects")
    requireHybridEquals(listOf(5 to 14), heard(AccessibilityEvent.TYPE_VIEW_TEXT_SELECTION_CHANGED), "and hears it")
    check(scene.endSelection(canvas))
    reports()

    // The second line is cut at the edge of the page. The stand-in has one box around the lines.
    write("Copy this whole note and this")
    scene.nodes.getValue(PAGE).height = 130f
    check(set(5, 24))
    val lines = "20 100 30 20 20 120 30 10"
    requireHybridEquals(listOf("2 5 24 none change $lines\nthis whole note and"), reports(), "a box for each line")
}

/** Draw [count] frames of 16 ms, or fewer when the canvas asks for no more. */
private fun Reader.frames(count: Int): Int {
    val asked = canvas.javaClass.getField("frameForTest")
    val clock = Class.forName("android.os.SystemClock")
    for (at in 0 until count) {
        val frame = asked.get(canvas) as Runnable? ?: return at
        asked.set(canvas, null)
        val now = clock.getMethod("uptimeMillis").invoke(null) as Long
        clock.getMethod("setUptimeMillisForTest", Long::class.java).invoke(null, now + 16)
        frame.run()
    }
    return count
}

/** A finger that rests at the edge of the page scrolls it, and the end of the selection stays under the finger. */
private fun Reader.pastTheEdge() {
    val page = scene.nodes.getValue(PAGE)
    // One line of 20 letters to each 20 pixels.
    val text = (0 until 80).joinToString("") { "line %03d of the text ".format(it).takeLast(20) }
    scene.nodes.getValue(NOTE).height = 1600f
    write(text)
    fun under(x: Int, y: Int) = (page.scrollY + y - 100).toInt() / 20 * 20 + (x - 20) / 10
    fun grabEnd(x: Int, y: Int) {
        menuAt()
        down(x, y)
    }
    hold(60)
    val start = scene.selection!!.range!!.start
    val end = scene.selection!!.range!!.end
    grabEnd(20 + end * 10 + 5, 130)
    move(105, 400)
    requireHybridEquals(0, frames(5), "a finger away from the edges")
    move(115, 699)
    requireHybridEquals(30, frames(30), "a finger that rests at the bottom")
    check(page.scrollY > 200f) { "the page went only to ${page.scrollY}" }
    val reached = scene.selection!!.range!!.end
    check(reached > 700 / 20 * 20) { "the end is still on the first screen, at $reached" }
    check(abs(reached - under(110, 690)) <= 21) { "the end at $reached left the finger at ${under(110, 690)}" }
    val stopped = page.scrollY
    up(115, 699)
    requireHybridEquals(0, frames(5), "a lift")
    requireHybridEquals(stopped, page.scrollY, "the page rests after the lift")
    choose(android.R.id.copy)
    requireHybridEquals(text.substring(start, reached), copied, "the text of both screens")

    // Hold the start and go back over the top.
    hold(60, 300)
    val anchor = scene.selection!!.range!!.end
    menuAt()
    down(20 + scene.selection!!.range!!.start % 20 * 10 - 5, 320)
    move(60, 1)
    check(frames(400) < 400) { "the scroll goes on at the top of the page" }
    requireHybridEquals(0f, page.scrollY, "the top of the page")
    up(60, 1)
    check(scene.selection!!.range!!.start < 20) { "the start is at ${scene.selection!!.range!!.start}" }
    requireHybridEquals(anchor, scene.selection!!.range!!.end, "the end stays")

    // The bottom of the page and a touch that the system takes end it too.
    menuAt()
    hold(60, 300)
    down(300, 60)
    up(300, 60)
    down(60, 300)
    rest()
    move(100, 699)
    check(frames(3) == 3)
    touch(MotionEvent.ACTION_CANCEL, 100, 699)
    requireHybridEquals(0, frames(3), "a touch that the system took")
    hold(60, 300)
    down(300, 60)
    up(300, 60)
    down(60, 300)
    rest()
    move(100, 699)
    check(frames(400) < 400) { "the scroll goes on at the bottom of the page" }
    requireHybridEquals(page.maxScrollY, page.scrollY, "the bottom of the page")
}

/** A page that the page around it has moved out of view stays where it is. */
private fun Reader.pastAHiddenPage() {
    val page = scene.nodes.getValue(PAGE).apply { height = 600f; scrollY = 400f }
    val inner = scene.nodes.getValue(BUTTON).apply {
        kind = KIND_SCROLL
        flags = FLAG_SCROLLS
        y = 800f
        height = 100f
        contentHeight = 1000f
    }
    scene.nodes.getValue(LINK).height = 1000f
    down(60, 410)
    rest()
    move(60, 1)
    check(frames(400) < 400)
    requireHybridEquals(0f, page.scrollY, "the outer page is at its top")
    // The inner page is now below the outer one, and the finger is on a bar below both.
    move(60, 699)
    check(frames(5) == 5) { "nothing scrolls" }
    requireHybridEquals(0f, inner.scrollY, "the hidden page")
    check(page.scrollY > 0f) { "the outer page rests" }
    check(scene.selectionScrolls)
    move(60, 300)
    val stopped = page.scrollY
    check(!scene.selectionScrolls)
    requireHybridEquals(0, frames(3), "no scroll frame off the edge")
    requireHybridEquals(stopped, page.scrollY, "leaving the edge")
    move(60, 699)
    check(frames(2) == 2 && scene.selectionScrolls)
    check(scene.endSelection(canvas))
    check(!scene.selectionScrolls)
    requireHybridEquals(0, frames(3), "ending the selection while scrolling")
}

/** The scene uses the node of a text that is gone for another text. */
private fun Reader.recycled() {
    check(step(NEXT, CHARACTER, extend = false))
    requireHybridEquals(1 to 1, spoken(), "the caret of the first text")
    check(set(0, 4))
    check(reports().isNotEmpty())
    val gone = scene.nodes.getValue(NOTE)
    fun page(revision: Long, vararg texts: Int) = scene.publish(
        revision, true, listOf(ToggleBox(PAGE, 0, listOf(0f, 0f, 400f, 700f), KIND_SCROLL, FLAG_SCROLLS, texts.toList())) +
            texts.map { ToggleBox(it, PAGE, listOf(20f, 100f, 200f, 40f), KIND_TEXT, FLAG_SELECTABLE) },
    )
    page(2)
    // The scene keeps all of the nodes that are gone, and takes the last one first.
    page(3, *IntArray(12) { 20 + it })
    val next = scene.nodes.values.single { it === gone }.id
    write("Another text", next)
    scene.keepSelection(canvas)
    expect("the first text is gone", null)
    requireHybridEquals(emptyList<String>(), reports(), "the next text never had a selection")
    requireHybridEquals(-1 to -1, spoken(next), "no caret in the next text")
}

internal fun testTextSelection(create: (SceneState) -> SelectionDesk, playStyle: (DoubleArray?) -> Unit) {
    ranges()
    fun reader(act: Reader.() -> Unit) = Reader(create).act()
    fun group(act: Reader.() -> Unit) = reader {
        scene.nodes.getValue(PAGE).apply {
            kind = KIND_BOX
            flags = FLAG_SELECTABLE
            // A scroller or stacking context can paint after the text that follows it.
            sourceChildren = children
            children = children.reversedArray()
        }
        scene.nodes.getValue(NOTE).flags = 0
        scene.nodes.getValue(PARAGRAPH).flags = 0
        act()
    }
    fun Reader.shrinkBackwards() {
        check(set(4, 4, PARAGRAPH))
        repeat(2) { check(step(PREVIOUS, WORD, id = PARAGRAPH)) }
        expect("back into the first paragraph", "note\nRead")
        check(step(NEXT, WORD))
    }
    group {
        shrinkBackwards()
        scene.drawHandles(canvas, Canvas())
        down(70, 330)
        move(100, 130)
        up(100, 130)
        expect("a handle cannot select only the break", "R")
    }
    group {
        scene.nodes.getValue(BUTTON).apply {
            kind = KIND_SCROLL
            flags = FLAG_SCROLLS
            contentHeight = 100f
            scrollY = 21f
        }
        scene.nodes.getValue(LINK).flags = 0
        hold(140)
        menuAt()
        down(170, 130)
        move(70, 220)
        up(70, 220)
        expect("the clipped line cannot take the handle", "n")
    }
    group {
        shrinkBackwards()
        check(step(PREVIOUS, WORD))
        expect("the anchor stays after Read", "note\nRead")
    }
    group {
        val changed = AccessibilityEvent.TYPE_VIEW_TEXT_SELECTION_CHANGED
        check(set(10, 14) && step(NEXT, WORD))
        check(step(PREVIOUS, WORD, id = PARAGRAPH))
        requireHybridEquals(listOf(10 to 14, -1 to -1), heard(changed), "the second paragraph loses selection")
        check(ask(COPY))
        requireHybridEquals(listOf(-1 to -1), heard(changed), "only the first paragraph remains to clear")
    }
    group {
        hold(140)
        expect("a word in a group", "note")
        requireHybridEquals(emptyList<String>(), reports(), "a text of a group has no listener")
        menuAt()
        down(170, 130)
        move(30, 330)
        expect("a handle just before the next paragraph", "note")
        move(70, 330)
        up(70, 330)
        expect("the handle in the next paragraph", "note\nRead")
        choose(android.R.id.selectAll)
        expect("the two paragraphs in reading order", "Copy this note\nRead the guide now")
        check(highlights(NOTE, false).isNotEmpty() && highlights(PARAGRAPH, false).isNotEmpty())
        requireHybridEquals(0 to 14, spoken(), "local offsets in the first paragraph")
        check(ask(AccessibilityNodeInfo.ACTION_COPY))
        val clears = heard(AccessibilityEvent.TYPE_VIEW_TEXT_SELECTION_CHANGED)
        requireHybridEquals(listOf(-1 to -1, -1 to -1), clears, "both paragraphs clear once")
        requireHybridEquals("Copy this note\nRead the guide now", copied, "copy across paragraphs")
        check(set(10, 14) && step(NEXT, WORD))
        expect("extend by word into the next text", "note\nRead")
        requireHybridEquals(0 to 4, spoken(PARAGRAPH), "local offsets of the last word")
        check(ask(COPY, PARAGRAPH))
        requireHybridEquals("note\nRead", copied, "copy from the second text")
        scene.nodes.getValue(NOTE).flags = FLAG_FIELD_COMPUTED
        hold(140)
        expect("excluded text", null)
    }
    reader { runs() }
    reader { layered(shaped = false) }
    reader { screenReader() }
    reader { recycled() }
    reader {
        check(set(0, 4))
        check(reports().isNotEmpty())
        val note = scene.nodes.getValue(NOTE)
        note.generation++
        note.inputToken = null
        scene.keepSelection(canvas)
        expect("a renewed text", null)
        requireHybridEquals(emptyList<String>(), reports(), "no report to the new generation")
    }
    reader { pastTheEdge() }
    reader { pastAHiddenPage() }
    reader { reported() }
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
        scene.nodes.getValue(NOTE).motion = CanvasMotion(0, 0, 0, 0f, 0f, 1f, null, scaleY = 0.5f)
        scene.motionIds.add(NOTE)
        playStyle(doubleArrayOf(0.0, 0.0, 1.0, 0.0, 1.0, Double.NaN, 0.0, 0.0, 0.5))
        canvas.syncGesturesFromScene()
        hold(140, 112)
        expect("a word of a text at half its height", "note")
        requireHybridEquals(Rect(120, 110, 160, 120), menuAt(), "the menu is beside the lower word")
        playStyle(null)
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
