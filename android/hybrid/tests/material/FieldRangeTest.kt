package exact.android

import android.app.Activity
import android.text.InputType
import android.view.KeyEvent
import android.view.inputmethod.EditorInfo
import android.widget.EditText
import android.widget.FrameLayout
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** An action selects a range of the focused field, and the keyboard then replaces that range alone. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class FieldRangeTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val page = FrameLayout(activity)
    private val scene = SceneState()
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, null,
        onDispatchText = { _, _, gen, _, _, settled -> settled(gen, true, false) },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )
    private val edit get() = fields.bindings.getValue(1).view
    private val selection get() = edit.selectionStart to edit.selectionEnd

    private fun open(text: String, what: Int = 0, hints: FieldHints? = null) {
        val field = SceneNode(1).apply {
            kind = KIND_FIELD
            flags = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_INPUT or what
            width = 200f
            height = 40f
            this.text = text
            fieldHints = hints
        }
        scene.roots = intArrayOf(1)
        scene.nodes[1] = field
        scene.editableIds.add(1)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        fields.sync(darkMode = false)
    }

    @Test fun anInputReplacesOnlyTheSelectedWord() = replaces(0)

    @Test fun aTextareaReplacesOnlyTheSelectedWord() = replaces(FLAG_FIELD_MULTILINE)

    private fun replaces(what: Int) {
        open("Hi 👋 blue sky", what)
        edit.clearFocus()
        val before = selection
        fields.selectRange(1, 6, 10)
        assertEquals("a field without the focus", before, selection)
        fields.applyFieldCommand(1, blur = false)
        fields.selectRange(1, 6, 10)
        assertEquals(6 to 10, selection)
        edit.onCreateInputConnection(EditorInfo())!!.commitText("red", 1)
        assertEquals("Hi 👋 red sky", edit.text.toString())
    }

    @Test fun aReadonlyFieldThatWasTappedSelectsToo() {
        open("Hi blue", FLAG_FIELD_READONLY)
        assertTrue(edit.requestFocus())
        fields.selectRange(1, 3, 7)
        assertEquals(3 to 7, selection)
    }

    @Test fun anActionFocusesAFieldAfterItsText() {
        val other = EditText(activity)
        for (what in intArrayOf(0, FLAG_FIELD_MULTILINE, FLAG_FIELD_READONLY)) {
            open("Hi blue", what)
            if (other.parent == null) page.addView(other)
            fun focus(caret: Int) {
                assertTrue(other.requestFocus())
                edit.setSelection(caret)
                fields.applyFieldCommand(1, blur = false)
                assertTrue(edit.isFocused)
            }
            focus(0)
            assertEquals(7 to 7, selection)
            focus(3)
            assertEquals("a caret that a person placed", 3 to 3, selection)
            edit.setSelection(0)
            fields.applyFieldCommand(1, blur = false)
            assertEquals("a field that has the focus", 0 to 0, selection)
            assertEquals(what != FLAG_FIELD_READONLY, edit.showSoftInputOnFocus)
        }
    }

    @Test fun aReadonlyFieldTakesNoKeysUntilTheAppUnlocksIt() {
        open("12", FLAG_FIELD_READONLY, FieldHints(2 shl 3, 0))
        fun type() = edit.dispatchKeyEvent(KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_3))
        fields.applyFieldCommand(1, blur = false)
        type()
        assertEquals("12", edit.text.toString())
        scene.nodes.getValue(1).flags = scene.nodes.getValue(1).flags and FLAG_FIELD_READONLY.inv()
        fields.sync(darkMode = false)
        type()
        assertEquals("123", edit.text.toString())
        assertEquals(InputType.TYPE_CLASS_NUMBER, edit.inputType)
    }

    @Test fun offsetsStayInTheTextAndOutOfACharacter() {
        open("Hi 👋 blue")
        fields.applyFieldCommand(1, blur = false)
        for ((asked, given) in listOf(
            (2 to 2) to (2 to 2),
            (4 to 5) to (3 to 5),
            (6 to Int.MAX_VALUE) to (6 to 10),
            (10 to 6) to (10 to 6),
            (Int.MAX_VALUE to Int.MAX_VALUE) to (10 to 10),
        )) {
            fields.selectRange(1, asked.first, asked.second)
            assertEquals("$asked", given, selection)
        }
    }

    @Test fun theWordThatAKeyboardStillMarksStays() {
        open("old ")
        fields.applyFieldCommand(1, blur = false)
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        keyboard.setComposingText("word", 1)
        fields.selectRange(1, 0, 3)
        assertEquals(0 to 3, selection)
        assertTrue(keyboard.commitText("new", 1))
        assertEquals("new word", edit.text.toString())
    }
}
