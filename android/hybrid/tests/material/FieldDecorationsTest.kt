package exact.android

import android.app.Activity
import android.content.ClipboardManager
import android.os.Parcel
import android.text.Spanned
import android.text.TextPaint
import android.text.TextUtils
import android.view.inputmethod.EditorInfo
import android.widget.FrameLayout
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The paint of a field's ranges leaves its text, caret, composition, undo and clipboard as they were. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class FieldDecorationsTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val page = FrameLayout(activity)
    private val sent = mutableListOf<String>()
    private val field = SceneNode(1).apply {
        kind = KIND_FIELD
        width = 200f
        height = 40f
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
    )
    private val edit get() = fields.bindings.getValue(field.id).view

    /** The app's answer: its text and the ranges it computed for it. */
    private fun answer(text: String, vararg ranges: DecorationRange, what: Int = 0) {
        field.flags = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_INPUT or what
        field.text = text
        field.decorations = ranges.toList()
        if (page.parent == null) {
            activity.setContentView(page)
            controller.windowFocusChanged(true)
        }
        fields.sync(darkMode = false)
    }

    private fun mention(start: Int, end: Int) = DecorationRange(start, end, 3, RED, YELLOW)

    /** What each character is painted with: `r` red, `R` red on yellow, `.` nothing. */
    private fun painted() = edit.text!!.indices.joinToString("") { at ->
        val paint = TextPaint()
        paint.color = 0
        edit.text!!.getSpans(at, at + 1, DecorationSpan::class.java).forEach { it.updateDrawState(paint) }
        if (paint.color != RED) "." else if (paint.bgColor == YELLOW) "R" else "r"
    }

    @Test fun anInputPaintsItsRanges() = paints(0)

    @Test fun aTextareaPaintsItsRanges() = paints(FLAG_FIELD_MULTILINE)

    private fun paints(what: Int) {
        answer("hi @sam", mention(3, 7), what = what)
        assertEquals("...RRRR", painted())
        answer("hi @sam", mention(0, 2), what = what)
        assertEquals("RR.....", painted())
        answer("hello", mention(1, 3), what = what)
        assertEquals("hello", edit.text.toString())
        assertEquals(".RR..", painted())
        field.decorations = null
        fields.sync(darkMode = false)
        assertEquals(".....", painted())
        assertEquals(0, edit.text!!.getSpans(0, 5, DecorationSpan::class.java).size)
    }

    @Test fun theRangesStayOnTheirCharactersUntilTheAppAnswers() {
        answer("hi @sam", mention(3, 7))
        assertTrue(edit.requestFocus())
        edit.text!!.insert(0, "oh ")
        assertEquals("......RRRR", painted())
        // A sync for another reason still holds the ranges of the earlier text.
        fields.sync(darkMode = false)
        assertEquals("......RRRR", painted())
        answer("oh hi @sam", mention(6, 10))
        edit.text!!.insert(10, "s")
        assertEquals("......RRRR.", painted())
        answer("oh hi @sams", mention(6, 11))
        assertEquals("......RRRRR", painted())
        assertEquals(listOf("oh hi @sam", "oh hi @sams"), sent)
    }

    /** The DOM, the web's script and the engine give a range the text typed at its start, not at its end. */
    @Test fun textAtTheStartOfARangeJoinsItUntilTheAppAnswers() {
        answer("hi @sam", mention(3, 7))
        assertTrue(edit.requestFocus())
        edit.text!!.insert(3, "x")
        assertEquals("...RRRRR", painted())
        answer("hi x@sam", mention(4, 8))
        assertEquals("....RRRR", painted())
    }

    @Test fun anInputShowsASelectionMadeBeforeTheAppAnswers() = selectsAheadOfTheApp(0)

    @Test fun aTextareaShowsASelectionMadeBeforeTheAppAnswers() = selectsAheadOfTheApp(FLAG_FIELD_MULTILINE)

    private fun selectsAheadOfTheApp(what: Int) {
        answer("hi @sam", mention(3, 7), what = what)
        assertTrue(edit.requestFocus())
        edit.text!!.insert(0, "oh ")
        edit.setSelection(7, 9)
        assertEquals("......RrrR", painted())
        edit.setSelection(8, 10)
        assertEquals("......RRrr", painted())
        edit.setSelection(2)
        assertEquals("......RRRR", painted())
        edit.setSelection(7, 9)
        answer("oh hi @sam", mention(6, 10), what = what)
        assertEquals("......RrrR", painted())
        edit.setSelection(0)
        assertEquals("......RRRR", painted())
    }

    @Test fun aCompositionKeepsItsRegionItsCaretAndItsPaint() {
        answer("hi ")
        assertTrue(edit.requestFocus())
        edit.setSelection(3)
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        keyboard.setComposingText("@sa", 1)
        answer("hi @sa", mention(3, 6))
        assertEquals("...RRR", painted())
        assertEquals(6 to 6, edit.selectionStart to edit.selectionEnd)
        keyboard.setComposingText("@sam", 1)
        assertEquals("The keyboard replaced its own word", "hi @sam", edit.text.toString())
        answer("hi @sam", mention(3, 7))
        assertEquals("...RRRR", painted())
        keyboard.finishComposingText()
        assertEquals(7 to 7, edit.selectionStart to edit.selectionEnd)
        assertEquals("...RRRR", painted())
    }

    @Test fun aSelectionShowsThroughTheBackground() {
        answer("hi @sam", mention(3, 7))
        assertTrue(edit.requestFocus())
        edit.setSelection(4, 6)
        assertEquals("...RrrR", painted())
        edit.setSelection(6, 4)
        assertEquals("...RrrR", painted())
        edit.setSelection(7)
        assertEquals("...RRRR", painted())
        edit.setSelection(0, 7)
        assertEquals("...rrrr", painted())
        edit.clearFocus()
        assertEquals("...RRRR", painted())
    }

    @Test fun undoAndCopyKnowNothingOfThePaint() {
        answer("hi @sam", mention(3, 7))
        assertTrue(edit.requestFocus())
        edit.setSelection(7)
        edit.text!!.insert(7, "!")
        answer("hi @sam!", mention(3, 7))
        assertTrue(edit.onTextContextMenuItem(android.R.id.undo))
        assertEquals("hi @sam", edit.text.toString())
        answer("hi @sam", mention(3, 7))
        assertEquals("...RRRR", painted())
        edit.setSelection(0, 7)
        edit.onTextContextMenuItem(android.R.id.copy)
        val clip = received(activity.getSystemService(ClipboardManager::class.java).primaryClip!!.getItemAt(0).text)
        assertEquals("hi @sam", clip.toString())
        assertEquals("Styles on the clipboard", 0, (clip as? Spanned)?.getSpans(0, 7, Any::class.java)?.size ?: 0)
    }

    /** Every app receives a clip in a parcel. Robolectric's clipboard hands over the object itself. */
    private fun received(text: CharSequence): CharSequence {
        val parcel = Parcel.obtain()
        TextUtils.writeToParcel(text, parcel, 0)
        parcel.setDataPosition(0)
        return TextUtils.CHAR_SEQUENCE_CREATOR.createFromParcel(parcel).also { parcel.recycle() }
    }

    private companion object {
        const val RED = 0xffd52052.toInt()
        const val YELLOW = 0xffffee88.toInt()
    }
}
