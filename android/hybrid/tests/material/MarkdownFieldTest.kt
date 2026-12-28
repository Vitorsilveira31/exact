package exact.android

import android.app.Activity
import android.graphics.Color
import android.graphics.Typeface
import android.os.Looper
import android.text.Editable
import android.text.InputFilter
import android.text.SpannableStringBuilder
import android.text.SpanWatcher
import android.text.Spannable
import android.text.Spanned
import android.text.TextPaint
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityManager
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.widget.FrameLayout
import java.io.File
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.shadows.ShadowLog

/**
 * A Markdown field draws its source, and `format` edits it. The rows of `markdown-page.md` come from the
 * shared engine by way of `src/fields/markdown.rs`; for other text a small reader stands in for it.
 */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class MarkdownFieldTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val page = FrameLayout(activity)
    private val sent = mutableListOf<String>()
    private val field = SceneNode(1).apply {
        kind = KIND_FIELD
        flags = WRITABLE
        width = 300f
        height = 400f
        fieldHints = FieldHints(MARKDOWN, 0)
    }
    private val scene = SceneState().apply {
        roots = intArrayOf(field.id)
        nodes[field.id] = field
        editableIds.add(field.id)
    }
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, null,
        onDispatchText = { _, _, gen, text, _, settled ->
            sent.add(text)
            settled(gen, true, false)
        },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    ).apply { markdown = Reader }
    private val edit get() = fields.bindings.getValue(field.id).view
    private val keyboard get() = edit.onCreateInputConnection(EditorInfo())!!

    /** Headings of the first level, and bold text between two pairs of asterisks. */
    private object Reader : MarkdownEngine() {
        override fun style(source: String): IntArray {
            if (source == PAGE) return ROWS.flatMap { row -> row.split(' ').take(3).map(String::toInt) }.toIntArray()
            val rows = mutableListOf<Int>()
            Regex("(?m)^# .*$").findAll(source).forEach { rows += listOf(it.range.first, it.range.last + 1, 256) }
            Regex("\\*\\*([^*\n]+)\\*\\*").findAll(source).forEach {
                val (start, end) = it.range.first to it.range.last + 1
                rows += listOf(start, start + 2, 64, start + 2, end - 2, 1, end - 2, end, 64)
            }
            return rows.toIntArray()
        }

        override fun format(source: String, start: Int, end: Int, words: String) = when (words) {
            "bold\n" -> arrayOf("$start $end ${start + 2} ${end + 2}", "**${source.substring(start, end)}**", "")
            "moveBlockUp\n" -> arrayOf("0 ${source.length} 0 0", "b\n\na", "Moved above a")
            else -> arrayOf("", "", "")
        }
    }

    private fun answer(text: String) {
        field.text = text
        if (page.parent == null) {
            activity.setContentView(page)
            controller.windowFocusChanged(true)
        }
        fields.sync(darkMode = false)
    }

    /** Why each `format` of [run] changed nothing, as the log says it. */
    private fun whys(run: () -> Unit): List<String> {
        ShadowLog.clear()
        run()
        return ShadowLog.getLogsForTag("Exact").map { it.msg.substringAfter("changes nothing. ") }
    }

    private fun Spanned.rows() = getSpans(0, length, MarkdownSpan::class.java)
        .map { MarkdownRow(getSpanStart(it), getSpanEnd(it), it.look) }.toSet()

    private val looper = shadowOf(Looper.getMainLooper())

    private fun rows() = edit.text!!.rows()

    private fun paint(at: Int) = TextPaint().apply {
        textSize = 20f
        color = Color.BLACK
        edit.text!!.getSpans(at, at + 1, MarkdownSpan::class.java).forEach { it.updateDrawState(this) }
    }

    @Test fun eachMarkHasItsLook() {
        answer(PAGE)
        assertEquals(ROWS.size, rows().size)
        fun at(text: String) = paint(PAGE.indexOf(text))
        assertEquals("a heading of the first level", 31f, at("Plan").textSize, 0.01f)
        assertEquals("a heading of the third level", 25f, at("Next").textSize, 0.01f)
        assertEquals(Typeface.BOLD, at("Plan").typeface.style)
        assertEquals(Typeface.BOLD, at("bold").typeface.style)
        assertEquals(Typeface.ITALIC, at("thin").typeface.style)
        assertTrue(at("old~~").isStrikeThruText && at("done").isStrikeThruText)
        for (code in listOf("code", "let x")) {
            assertEquals(Typeface.create(Typeface.MONOSPACE, Typeface.NORMAL), at(code).typeface)
        }
        assertTrue(at("a link").isUnderlineText)
        for (dim in listOf("# Plan", "**bold", "~~old", "](https", "A quote", "- [x]", "```")) {
            assertEquals(dim, 153, Color.alpha(at(dim).color))
        }
        assertEquals("plain text", 20f, at("Some").textSize, 0f)
        assertEquals(255, Color.alpha(at("Some").color))
        assertEquals("the value stays the source", PAGE, edit.text.toString())
        val copy = SpannableStringBuilder(edit.text!!, 0, edit.length())
        assertTrue("the clipboard and the keyboard get the text alone", copy.rows().isEmpty())
    }

    @Test fun anEditRestylesItsParagraphAlone() {
        val line = "Some **bold** text\n"
        answer(line.repeat(200))
        assertEquals(600, rows().size)
        val changed = mutableListOf<Int>()
        edit.text!!.setSpan(object : SpanWatcher {
            override fun onSpanAdded(text: Spannable, what: Any, start: Int, end: Int) = note(what, start)
            override fun onSpanRemoved(text: Spannable, what: Any, start: Int, end: Int) = note(what, start)
            override fun onSpanChanged(text: Spannable, what: Any, a: Int, b: Int, c: Int, d: Int) {}
            private fun note(what: Any, start: Int) {
                if (what is MarkdownSpan) changed += start / line.length
            }
        }, 0, edit.length(), Spanned.SPAN_INCLUSIVE_INCLUSIVE)
        val middle = 100 * line.length
        edit.text!!.insert(middle + 9, "e")
        assertEquals("an edit inside the bold word", emptyList<Int>(), changed)
        edit.text!!.delete(middle, middle + "Some **".length)
        assertEquals("the word is no longer bold", setOf(100), changed.toSet())
        assertEquals(597, rows().size)
        changed.clear()
        fields.sync(darkMode = true)
        assertEquals(emptyList<Int>(), changed)
    }

    @Test fun composedTextWaitsForItsEnd() {
        answer("# ")
        fields.applyFieldCommand(field.id, blur = false)
        val keyboard = keyboard
        keyboard.setComposingText("に", 1)
        assertEquals("the heading grows with the text", setOf(MarkdownRow(0, 3, 256)), rows())
        keyboard.commitText("日本", 1)
        keyboard.commitText(" **", 1)
        keyboard.setComposingText("ご**", 1)
        assertEquals("# 日本 **ご**", edit.text.toString())
        assertEquals("only the marker before the composed text", setOf(MarkdownRow(0, 10, 256), MarkdownRow(5, 7, 64)), rows())
        keyboard.finishComposingText()
        assertEquals(4, rows().size)
    }

    @Test fun composedTextGetsItsStylesWhenTheFocusLeaves() {
        answer("a ")
        fields.applyFieldCommand(field.id, blur = false)
        // The keyboard sends nothing more.
        keyboard.setComposingText("**ご**", 1)
        assertEquals(0, rows().size)
        fields.applyFieldCommand(field.id, blur = true)
        assertEquals("a **ご**", edit.text.toString())
        assertEquals(3, rows().size)
    }

    @Test fun aPlainFieldLooksForNoSpans() {
        field.fieldHints = FieldHints(0, 0)
        answer("")
        var looks = 0
        edit.setEditableFactory(object : Editable.Factory() {
            override fun newEditable(source: CharSequence) = object : SpannableStringBuilder(source) {
                override fun <T : Any?> getSpans(start: Int, end: Int, kind: Class<T>?): Array<T> {
                    if (kind == MarkdownSpan::class.java) looks++
                    return super.getSpans(start, end, kind)
                }
            }
        })
        answer("a ")
        fields.applyFieldCommand(field.id, blur = false)
        val keyboard = keyboard
        keyboard.setComposingText("**b", 1)
        keyboard.setComposingText("**b**", 1)
        keyboard.finishComposingText()
        assertEquals("a **b**", edit.text.toString())
        assertEquals(0, looks)
    }

    @Test fun formatIsOneEditAndOneUndo() {
        answer("a word here")
        fields.applyFieldCommand(field.id, blur = false)
        edit.setSelection(6, 2)
        fields.formatField(field.id, "bold\n")
        assertEquals("a **word** here", edit.text.toString())
        assertEquals("the selection keeps its direction", 8 to 4, edit.selectionStart to edit.selectionEnd)
        assertEquals(listOf("a **word** here"), sent)
        assertEquals(3, rows().size)
        assertTrue(edit.onTextContextMenuItem(android.R.id.undo))
        assertEquals("a word here", edit.text.toString())
        assertEquals(0, rows().size)
        assertTrue(edit.onTextContextMenuItem(android.R.id.redo))
        assertEquals("a **word** here", edit.text.toString())
    }

    @Test fun formatEndsTheWordThatAKeyboardMarks() {
        answer("a ")
        fields.applyFieldCommand(field.id, blur = false)
        keyboard.setComposingText("word", 1)
        // A replacement of the whole word would drop its mark by itself.
        edit.setSelection(3, 5)
        fields.formatField(field.id, "bold\n")
        assertEquals("a w**or**d", edit.text.toString())
        assertEquals("no marked word", -1, BaseInputConnection.getComposingSpanStart(edit.text))
        assertEquals("a w**or**d", sent.last())
    }

    @Test fun commandsAfterAFormatWaitForTheKeyboardWithIt() {
        answer("a word here")
        fields.applyFieldCommand(field.id, blur = false)
        edit.setSelection(2, 6)
        val keyboard = keyboard
        looper.idle()
        keyboard.beginBatchEdit()
        fields.inOrder(field.id) { fields.formatField(field.id, "bold\n") }
        fields.inOrder(field.id) { fields.selectRange(field.id, 0, 1) }
        fields.inOrder(field.id) { fields.formatField(field.id, "bold\n") }
        val seen = mutableListOf<String>()
        fields.inOrder(field.id) { seen += edit.text.toString() }
        repeat(3) {
            assertTrue("nothing runs while the batch is open", looper.isIdle)
            keyboard.setSelection(2, 6)
            looper.idle()
        }
        assertEquals("a word here", edit.text.toString())
        keyboard.endBatchEdit()
        looper.idle()
        assertEquals(listOf("**a** **word** here"), seen)
        fields.inOrder(field.id) { seen += "at once" }
        assertEquals("at once", seen.last())
    }

    /** Commands that wait for a batch which never ends: a `format`, one for its field and one for another element. */
    private fun waitForever(ran: MutableList<String>) {
        answer("word")
        fields.applyFieldCommand(field.id, blur = false)
        looper.idle()
        keyboard.beginBatchEdit()
        fields.inOrder(field.id) { fields.formatField(field.id, "bold\n") }
        fields.inOrder(field.id) { ran += "the field" }
        fields.inOrder(2) { ran += "another" }
        assertEquals(emptyList<String>(), ran)
        assertTrue("nothing asks for the end of the batch", looper.isIdle)
    }

    @Test fun commandsOfAFieldThatGoesAwayAreDropped() {
        val ran = mutableListOf<String>()
        scene.nodes[2] = SceneNode(2)
        waitForever(ran)
        scene.nodes.remove(field.id)
        scene.editableIds.remove(field.id)
        fields.sync(darkMode = false)
        looper.idle()
        assertEquals(listOf("another"), ran)
        fields.inOrder(2) { ran += "at once" }
        assertEquals("at once", ran.last())
    }

    @Test fun commandsOfAReplacedFieldAreDropped() {
        val ran = mutableListOf<String>()
        waitForever(ran)
        field.generation++
        answer("other")
        looper.idle()
        edit.onCreateInputConnection(EditorInfo())
        looper.idle()
        assertEquals("other", edit.text.toString())
        assertEquals(listOf("another"), ran)
    }

    @Test fun commandsOfAHostThatGoesAwayAreDropped() {
        val ran = mutableListOf<String>()
        waitForever(ran)
        fields.destroy()
        looper.idle()
        assertEquals(emptyList<String>(), ran)
    }

    @Test fun aBlockThatMovesIsSaid() {
        shadowOf(activity.getSystemService(AccessibilityManager::class.java)).setEnabled(true)
        val said = mutableListOf<String>()
        page.accessibilityDelegate = object : View.AccessibilityDelegate() {
            override fun onRequestSendAccessibilityEvent(host: ViewGroup, child: View, event: AccessibilityEvent): Boolean {
                if (event.eventType == AccessibilityEvent.TYPE_ANNOUNCEMENT) said += event.text.joinToString()
                return true
            }
        }
        answer("a\nb")
        fields.applyFieldCommand(field.id, blur = false)
        edit.filters += InputFilter.LengthFilter(3)
        assertEquals(
            listOf("The result is longer than the field's `maxlength`."), whys { fields.formatField(field.id, "moveBlockUp\n") },
        )
        assertEquals("a\nb", edit.text.toString())
        assertEquals(emptyList<String>(), said)
        edit.filters = emptyArray()
        fields.formatField(field.id, "moveBlockUp\n")
        assertEquals("b\n\na", edit.text.toString())
        assertEquals(listOf("Moved above a"), said)
    }

    @Test fun formatFocusesTheFieldButABlockMoveDoesNot() {
        answer("word")
        edit.clearFocus()
        assertEquals(listOf("The field does not have the focus."), whys { fields.formatField(field.id, "moveBlockUp\n") })
        assertFalse(edit.isFocused)
        fields.formatField(field.id, "bold\n")
        assertTrue(edit.isFocused)
        assertEquals("word****", edit.text.toString())
    }

    @Test fun formatLeavesAFieldThatItCannotEdit() {
        answer("word")
        fields.applyFieldCommand(field.id, blur = false)
        edit.setSelection(0, 4)
        fun refuses(words: String, why: String) {
            assertEquals(listOf(why), whys { fields.formatField(field.id, words) })
            assertEquals("word", edit.text.toString())
        }
        refuses("heading\n", "It does not apply to this text or selection.")
        edit.filters += InputFilter.LengthFilter(7)
        refuses("bold\n", "The result is longer than the field's `maxlength`.")
        edit.filters = emptyArray()
        field.flags = WRITABLE or FLAG_FIELD_READONLY
        fields.sync(darkMode = false)
        refuses("bold\n", "No Markdown field with this id is open for editing.")
        assertEquals(
            listOf("No Markdown field with this id is open for editing."), whys { fields.formatField(99, "bold\n") },
        )
        field.flags = WRITABLE
        field.fieldHints = FieldHints(0, 0)
        fields.sync(darkMode = false)
        refuses("bold\n", "No Markdown field with this id is open for editing.")
    }

    @Test fun markupThatTurnsOffLeavesPlainText() {
        answer("# a **b**")
        assertEquals(4, rows().size)
        field.fieldHints = FieldHints(0, 0)
        answer("# a **b**")
        assertEquals(0, rows().size)
        field.fieldHints = FieldHints(MARKDOWN, 0)
        answer("# a **c**")
        assertEquals("the app's text", 4, rows().size)
    }

    private companion object {
        const val MARKDOWN = 1 shl 24
        const val WRITABLE = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_INPUT or FLAG_FIELD_MULTILINE
        val TESTS = generateSequence(File("").absoluteFile, File::getParentFile)
            .map { File(it, "android/hybrid/tests/jvm") }.first(File::isDirectory)
        val PAGE = File(TESTS, "markdown-page.md").readText()
        val ROWS = File(TESTS, "markdown-page.rows").readLines()
    }
}
