package exact.android

import android.app.Activity
import android.content.ClipboardManager
import android.graphics.Bitmap
import android.graphics.Canvas
import android.text.SpanWatcher
import android.text.Spannable
import android.text.Spanned
import android.text.TextPaint
import android.text.TextUtils
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.ExtractedTextRequest
import android.widget.FrameLayout
import android.widget.TextView
import kotlin.math.ceil
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** A text area shows a mention as one pill over its source, and no edit leaves a part of it (LLP 1045.000). */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class FieldAtomsTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val page = FrameLayout(activity)
    private val field = SceneNode(1).apply {
        kind = KIND_FIELD
        width = 300f
        height = 120f
        fontSize = 20f
        flags = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_INPUT or FLAG_FIELD_MULTILINE
    }
    private val scene = SceneState().apply {
        roots = intArrayOf(field.id)
        nodes[field.id] = field
        editableIds.add(field.id)
    }
    private val sent = mutableListOf<String>()
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, null,
        onDispatchText = { _, _, gen, text, _, settled ->
            sent.add(text)
            field.text = text
            settled(gen, true, false)
        },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )
    private val edit get() = fields.bindings.getValue(field.id).view

    // The library that reads a field's text is not in this process. A face's token ends at a space.
    private fun read(source: String, kinds: String, faces: String): String {
        assertEquals("kinds" to "faces", kinds to faces)
        return Regex("(?<!\\S)@(ada|bo)(?=\\s)").findAll(source).joinToString(",", "[", "]") {
            val name = if (it.value == "@ada") "Ada Lovelace" else "Bo"
            "[${it.range.first},${it.range.last + 1},${if (it.value == "@ada") 1 else 0},\"$name\",\"Mention of $name\"]"
        }
    }

    private fun row(source: String) =
        """[0,0,"2 0 0 ",0,"","$source",0,-1,null,null,null,0,0,"2 1 0.5 "]"""

    private fun open(text: String, face: String = row("@ada")) {
        field.text = text
        field.fieldAtoms = FieldAtoms("""["kinds","faces",[${row("")},$face]]""", false, ::read)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        fields.sync(darkMode = false)
        layout()
        assertTrue(edit.requestFocus())
    }

    private fun layout() {
        val exact = { size: Int -> View.MeasureSpec.makeMeasureSpec(size, View.MeasureSpec.EXACTLY) }
        page.measure(exact(400), exact(400))
        page.layout(0, 0, 400, 400)
    }

    /** The text with `<` and `>` around each pill, `|` at the caret, or `[` and `]` around the selection. */
    private fun shown(): String {
        val text = edit.text!!
        val marks = List(text.length + 1) { StringBuilder() }
        for (pill in text.getSpans(0, text.length, AtomSpan::class.java)) marks[text.getSpanEnd(pill)].append('>')
        if (edit.selectionStart == edit.selectionEnd) marks[edit.selectionStart].append('|') else {
            marks[maxOf(edit.selectionStart, edit.selectionEnd)].append(']')
            marks[minOf(edit.selectionStart, edit.selectionEnd)].append('[')
        }
        for (pill in text.getSpans(0, text.length, AtomSpan::class.java)) marks[text.getSpanStart(pill)].append('<')
        return marks.indices.joinToString("") { "${marks[it]}${text.getOrNull(it) ?: ""}" }
    }

    private fun press(code: Int, meta: Int = 0) = listOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP).forEach {
        edit.dispatchKeyEvent(KeyEvent(0, 0, it, code, 0, meta))
    }

    @Test fun aMentionShowsItsLabelOverItsSource() {
        open("hi @ada and @cy ")
        edit.setSelection(0)
        assertEquals("|hi <@ada> and @cy ", shown())
        val pill = edit.text!!.getSpans(0, edit.length(), AtomSpan::class.java).single()
        // At 20 px of text the row asks for 2 px on either side, an icon of 20 px and a gap of 10 px.
        val label = ceil(edit.paint.measureText("Ada Lovelace") + 34).toInt()
        assertEquals(label, pill.getSize(edit.paint, edit.text, 3, 7, null))
        assertEquals("hi @ada and @cy ", edit.text.toString())
    }

    @Test fun aMentionReturnsWhenTheAppTakesBackAnEdit() {
        field.flags = field.flags or FLAG_FIELD_COMPUTED
        open("hi @ada ")
        edit.setSelection(edit.length())
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        // The pills are not read again while the keyboard marks a word.
        keyboard.setComposingText("x", 1)
        assertEquals("hi @ada x", sent.last())
        field.text = "hi @ada "
        fields.sync(darkMode = false)
        keyboard.finishComposingText()
        assertEquals("hi <@ada> |", shown())
    }

    @Test fun textGoesOnEitherSideOfAMention() {
        open("hi @ada ok")
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        edit.setSelection(3)
        keyboard.commitText("dear ", 1)
        assertEquals("hi dear |<@ada> ok", shown())
        edit.setSelection(13)
        keyboard.commitText("and ", 1)
        assertEquals("hi dear <@ada> and |ok", shown())
        // A letter right after the token makes another word, which has no face.
        edit.setSelection(12)
        keyboard.commitText("m", 1)
        assertEquals("hi dear @adam| and ok", shown())
        assertEquals("hi dear @adam and ok", sent.last())
    }

    @Test fun aTypedMentionBecomesOneAtItsSpace() {
        open("")
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        keyboard.commitText("@", 1)
        keyboard.setComposingText("ada", 1)
        assertEquals("@ada|", shown())
        keyboard.beginBatchEdit()
        keyboard.commitText("ada", 1)
        keyboard.commitText(" ", 1)
        keyboard.endBatchEdit()
        assertEquals("<@ada> |", shown())
        assertEquals("@ada ", sent.last())
    }

    @Test fun aCaretAndASelectionPassAMentionWhole() {
        open("a @ada b")
        edit.setSelection(2)
        press(KeyEvent.KEYCODE_DPAD_RIGHT)
        assertEquals("a <@ada>| b", shown())
        press(KeyEvent.KEYCODE_DPAD_LEFT)
        assertEquals("a |<@ada> b", shown())
        // The editor reads Shift from its own press.
        edit.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_SHIFT_LEFT))
        press(KeyEvent.KEYCODE_DPAD_RIGHT, KeyEvent.META_SHIFT_ON or KeyEvent.META_SHIFT_LEFT_ON)
        edit.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_SHIFT_LEFT))
        assertEquals("a [<@ada>] b", shown())
        edit.setSelection(0)
        edit.setSelection(4)
        assertEquals("a <@ada>| b", shown())
        // A double tap selects the word that Android finds in the source.
        edit.setSelection(3, 6)
        assertEquals("a [<@ada>] b", shown())
        edit.setSelection(0, 4)
        assertEquals("[a <@ada>] b", shown())
        edit.setSelection(0, 5)
        assertEquals("[a ]<@ada> b", shown())
        edit.setSelection(8, 4)
        assertEquals("a [<@ada> b]", shown())
    }

    @Test fun backspaceSelectsAMentionThenDeletesIt() {
        open("a @ada b")
        edit.setSelection(6)
        press(KeyEvent.KEYCODE_DEL)
        assertEquals("a [<@ada>] b", shown())
        press(KeyEvent.KEYCODE_DEL)
        assertEquals("a | b", shown())
    }

    @Test fun deleteAndAKeyboardsBackspaceSelectItToo() {
        open("a @ada b")
        edit.setSelection(2)
        press(KeyEvent.KEYCODE_FORWARD_DEL)
        assertEquals("a [<@ada>] b", shown())
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        edit.setSelection(6)
        keyboard.deleteSurroundingText(1, 0)
        assertEquals("a [<@ada>] b", shown())
        // More than one character goes, so the whole token does.
        edit.setSelection(7)
        keyboard.deleteSurroundingText(3, 0)
        assertEquals("a |b", shown())
    }

    @Test fun anEditThatWouldCutAMentionTakesAllOfIt() {
        open("a @ada b @bo c")
        edit.text!!.replace(4, 8, "x")
        assertEquals("a x <@bo> c", shown().replace("|", ""))
        edit.text!!.insert(6, "y")
        assertEquals("a x @boy c", shown().replace("|", ""))
    }

    @Test fun undoWritesBackWhatWasThere() {
        open("")
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        for (piece in listOf("@a", "da ")) keyboard.commitText(piece, 1)
        assertEquals("<@ada> |", shown())
        edit.setSelection(4)
        press(KeyEvent.KEYCODE_DEL)
        press(KeyEvent.KEYCODE_DEL)
        assertEquals("| ", shown())
        edit.onTextContextMenuItem(android.R.id.undo)
        assertEquals("@ada ", edit.text.toString())
        assertEquals(1, edit.text!!.getSpans(0, 5, AtomSpan::class.java).size)
        edit.onTextContextMenuItem(android.R.id.redo)
        assertEquals("| ", shown())
        while (edit.canUndoText()) edit.onTextContextMenuItem(android.R.id.undo)
        assertEquals("", edit.text.toString())
    }

    private fun TextView.canUndoText(): Boolean {
        val before = text.toString()
        onTextContextMenuItem(android.R.id.undo)
        return text.toString() != before
    }

    @Test fun aCopiedMentionIsItsSource() {
        open("a @ada b")
        edit.setSelection(1, 7)
        edit.onTextContextMenuItem(android.R.id.copy)
        val clip = activity.getSystemService(ClipboardManager::class.java).primaryClip!!.getItemAt(0).text
        assertEquals(" @ada ", clip.toString())
        edit.setSelection(8)
        edit.onTextContextMenuItem(android.R.id.pasteAsPlainText)
        assertEquals("a <@ada> b <@ada> |", shown())
    }

    @Test fun theKeyboardReadsNoWordInAMention() {
        open("a @ada b")
        edit.setSelection(7)
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        val hidden = PLACE.toString().repeat(4)
        assertEquals("a $hidden ", keyboard.getTextBeforeCursor(20, 0).toString())
        assertEquals("$hidden ", keyboard.getTextBeforeCursor(5, 0).toString())
        assertEquals("b", keyboard.getTextAfterCursor(20, 0).toString())
        assertEquals("a $hidden b", keyboard.getExtractedText(ExtractedTextRequest(), 0).text.toString())
        edit.setSelection(0)
        assertEquals("a $hidden b", keyboard.getTextAfterCursor(20, 0).toString())
    }

    @Config(sdk = [36])
    @Test fun aKeyboardThatOpensLearnsTheSelection() {
        open("a @ada b")
        edit.setSelection(2, 7)
        val info = EditorInfo()
        edit.onCreateInputConnection(info)
        val hidden = PLACE.toString().repeat(4)
        assertEquals(2 to 7, info.initialSelStart to info.initialSelEnd)
        assertEquals("a ", info.getInitialTextBeforeCursor(20, 0).toString())
        assertEquals("$hidden ", info.getInitialSelectedText(0).toString())
        assertEquals("b", info.getInitialTextAfterCursor(20, 0).toString())
    }

    @Test fun aCaretInTextThatBecomesAMentionLeavesIt() {
        open("a @bo b", row("@ada"))
        edit.setSelection(4)
        field.text = "a @ada b"
        fields.sync(darkMode = false)
        assertEquals("a <@ada>| b", shown())
        field.fieldAtoms = null
        fields.sync(darkMode = false)
        edit.setSelection(4, 7)
        field.fieldAtoms = FieldAtoms("""["kinds","faces",[${row("")},${row("@ada")}]]""", false, ::read)
        fields.sync(darkMode = false)
        assertEquals("a [<@ada> ]b", shown())
    }

    @Test @GraphicsMode(GraphicsMode.Mode.NATIVE)
    fun aFieldRestoresLigaturesWhenSpacingClears() {
        open("office")
        for (spacing in listOf(0f, 0.25f, -0.25f, 0f)) {
            field.letterSpacing = spacing
            fields.sync(darkMode = false)
            assertEquals("spacing $spacing", if (spacing == 0f) 4 else 6, edit.paint.officeAdvances())
        }
    }

    @Test fun aLabelFollowsTheLanguageAndTheSpacingOfItsField() {
        open("a @ada b")
        val style = AtomSpan::class.java.getDeclaredField("style").apply { isAccessible = true }
        val paint = { style.get(edit.text!!.getSpans(0, 8, AtomSpan::class.java).single()) as TextPaint }
        field.language = "ja"
        field.letterSpacing = 4f
        fields.sync(darkMode = false)
        assertEquals("ja", edit.textLocale.toLanguageTag())
        assertEquals("ja", paint().textLocale.toLanguageTag())
        assertEquals(edit.letterSpacing, paint().letterSpacing, 0f)
    }

    @Test fun aPillTakesTheColourOfItsField() {
        val style = AtomSpan::class.java.getDeclaredField("style").apply { isAccessible = true }
        val ink = { (style.get(edit.text!!.getSpans(0, 8, AtomSpan::class.java).single()) as TextPaint).color }
        field.textColor = 0xFF336699.toInt()
        field.textFlags = 16
        open("a @ada b")
        assertEquals(0xFF336699.toInt(), ink())
        field.textFlags = 0
        fields.sync(darkMode = true)
        assertEquals(edit.currentTextColor, ink())
        fields.sync(darkMode = false)
        assertEquals(edit.currentTextColor, ink())
    }

    @Test fun onlyThePillsOfAPictureThatArrivedAreDrawnAgain() {
        open("a @ada b", row("@ada").replace(",0,\"\",", ",1,\"a.png\","))
        var drawn = 0
        val watcher = object : SpanWatcher {
            override fun onSpanAdded(text: Spannable, what: Any, start: Int, end: Int) {}
            override fun onSpanRemoved(text: Spannable, what: Any, start: Int, end: Int) {}
            override fun onSpanChanged(text: Spannable, what: Any, os: Int, oe: Int, ns: Int, ne: Int) {
                if (what is AtomSpan) drawn++
            }
        }
        edit.text!!.setSpan(watcher, 0, edit.length(), Spanned.SPAN_INCLUSIVE_INCLUSIVE)
        fields.redrawPills(listOf("b.png"))
        assertEquals(0, drawn)
        fields.redrawPills(listOf("b.png", "a.png"))
        assertEquals(1, drawn)
    }

    /** An icon that has to load asks for its picture, and a filled pill still shows that it is selected. */
    @GraphicsMode(GraphicsMode.Mode.NATIVE)
    @Test fun aPillDrawsOverTheHighlightAndAsksForItsPicture() {
        val opaque = row("@ada").replace("0,-1,null,null", "0,-1,null,[4278190335,4278190335]").replace(",0,\"\",", ",1,\"a.png\",")
        open("a @ada b", opaque)
        val picture = { Bitmap.createBitmap(400, 400, Bitmap.Config.ARGB_8888).also { edit.draw(Canvas(it)) } }
        edit.setSelection(0)
        val plain = picture()
        edit.setSelection(2, 6)
        val pill = edit.text!!.getSpans(0, 8, AtomSpan::class.java).single()
        val (x, y) = (pill.box.left + edit.compoundPaddingLeft + 2).toInt() to (pill.box.centerY() + edit.extendedPaddingTop).toInt()
        assertTrue(plain.getPixel(x, y) != picture().getPixel(x, y))
        assertEquals("a.png", pill.atom!!.picture)
        edit.redrawPills(listOf("a.png"))
        assertEquals("a [<@ada>] b", shown())
    }

    @GraphicsMode(GraphicsMode.Mode.NATIVE)
    @Test fun theHighlightOfAPillStaysWhereTheTextIs() {
        val opaque = row("@ada").replace("0,-1,null,null", "0,-1,null,[4278190335,4278190335]")
        open("a @ada b" + "\nx".repeat(30), opaque)
        edit.setPadding(20, 40, 20, 40)
        layout()
        val row = { edit.layout.getLineBottom(0) + edit.extendedPaddingTop - edit.scrollY }
        val picture = { Bitmap.createBitmap(400, 400, Bitmap.Config.ARGB_8888).also { edit.draw(Canvas(it).apply { translate(0f, -edit.scrollY.toFloat()) }) } }
        edit.setSelection(0)
        // The first line is in the padding, above the text that shows.
        edit.scrollTo(0, edit.layout.getLineBottom(0) + 10)
        assertTrue("${row()}", row() in 20..40)
        val plain = picture()
        edit.setSelection(2, 6)
        edit.scrollTo(0, edit.layout.getLineBottom(0) + 10)
        val selected = picture()
        for (y in 0 until 40) for (x in 0 until edit.width) assertEquals("$x $y", plain.getPixel(x, y), selected.getPixel(x, y))
    }

    @Test fun aMentionFollowsTheTextAndTheLooksOfTheApp() {
        open("a @ada b")
        val first = edit.text!!.getSpans(0, 8, AtomSpan::class.java).single()
        fields.sync(darkMode = false)
        edit.text!!.append("c")
        assertTrue(first === edit.text!!.getSpans(0, 9, AtomSpan::class.java).single())
        field.text = "@bo a"
        fields.sync(darkMode = false)
        assertEquals("<@bo> a", shown().replace("|", ""))
        field.fieldAtoms = null
        fields.sync(darkMode = false)
        assertEquals("@bo a", shown().replace("|", ""))
        assertFalse(TextUtils.isEmpty(edit.text))
    }
}
