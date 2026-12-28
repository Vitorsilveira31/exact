package exact.android

import android.app.Activity
import android.graphics.Typeface
import android.os.Build
import android.os.Looper
import android.text.Editable
import android.text.Spanned
import android.text.method.DigitsKeyListener
import android.text.style.StyleSpan
import android.view.View
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import android.widget.FrameLayout
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements
import org.robolectric.shadow.api.Shadow
import org.robolectric.shadows.ShadowInputMethodManager
import org.robolectric.util.ReflectionHelpers

@Implements(InputMethodManager::class)
class Restarts : ShadowInputMethodManager() {
    val restarted = mutableListOf<View>()
    @Implementation override fun restartInput(view: View) { restarted += view }
    /** What `setText` calls since API 33. It too drops the letters on their way. */
    @Implementation(minSdk = 33) fun invalidateInput(view: View) { restarted += view }
}

/** A bound field while a keyboard marks the word it writes: what the app hears, and when its answer applies. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class FieldComposingTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val page = FrameLayout(activity)
    private val sent = mutableListOf<String>()
    private val unsettled = ArrayDeque<() -> Unit>()
    /** What the app writes into the field when it hears a text. Null leaves the edit for [settle]. */
    private var answer: ((String) -> String)? = { it }
    private val field = SceneNode(1).apply {
        kind = KIND_FIELD
        width = 200f
        height = 40f
        flags = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_INPUT or FLAG_FIELD_COMPUTED
    }
    private val scene = SceneState().apply {
        roots = intArrayOf(field.id)
        nodes[field.id] = field
        editableIds.add(field.id)
    }
    private val fields: ExactFieldHost = ExactFieldHost(
        activity, activity.packageName, page, scene, null,
        onDispatchText = { _, _, gen, text, secure, settled ->
            sent += if (secure) "hidden $text" else text
            val app = answer
            if (app == null) {
                unsettled += { settled(gen, true, false) }
            } else {
                write(app(text))
                settled(gen, true, false)
            }
        },
        onDispatchEnd = { _, _, _, end, _, _ -> sent += "submit ${end.value}" }, onDispatchFocus = { _, _, _, _ -> },
    )
    private val edit get() = fields.bindings.getValue(field.id).view
    private val marked get() = BaseInputConnection.getComposingSpanStart(edit.text) >= 0

    private fun write(text: String) {
        field.text = text
        fields.sync(darkMode = false)
    }

    private fun keyboard(text: String = "") = run {
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        write(text)
        assertTrue(edit.requestFocus())
        edit.setSelection(text.length)
        edit.onCreateInputConnection(EditorInfo())!!
    }

    private fun heard(vararg expected: String) {
        assertEquals(expected.toList(), sent)
        sent.clear()
    }

    @Test fun eachChangeOfTheMarkedWordIsOneInput() {
        val keyboard = keyboard("today ")
        keyboard.setComposingText("e", 1)
        heard("today e")
        keyboard.setComposingText("er", 1)
        heard("today er")
        assertTrue(marked)
        keyboard.finishComposingText()
        heard()
        // Marking a word that is there changes nothing.
        keyboard.setComposingRegion(6, 8)
        heard()
        keyboard.commitText("ere", 1)
        keyboard.commitText(" ", 1)
        heard("today ere", "today ere ")
    }

    @Test fun aBatchIsOneInputAlsoWhenItLeavesAMark() {
        val keyboard = keyboard()
        keyboard.beginBatchEdit()
        keyboard.commitText("a ", 1)
        keyboard.setComposingText("b", 1)
        heard()
        keyboard.endBatchEdit()
        heard("a b")
        assertTrue(marked)
    }

    @Test fun anotherValueWaitsForTheEndOfTheComposition() {
        answer = { it.uppercase() }
        val keyboard = keyboard()
        keyboard.setComposingText("est", 1)
        assertEquals("est", edit.text.toString())
        // The keyboard moves the caret in the word before it writes the word again.
        keyboard.setSelection(1, 1)
        keyboard.setComposingText("rest", 1)
        assertEquals("rest", edit.text.toString())
        assertTrue(marked)
        keyboard.finishComposingText()
        assertEquals("REST", edit.text.toString())
        heard("est", "rest")
    }

    @Test fun aRefusedEditGoesBackAtTheEndOfTheComposition() {
        answer = { it.take(2) }
        val keyboard = keyboard("ab")
        keyboard.setComposingText("c", 1)
        keyboard.setComposingText("cd", 1)
        assertEquals("abcd", edit.text.toString())
        // Confirming the same text writes it again.
        keyboard.commitText("cd", 1)
        assertEquals("ab", edit.text.toString())
        heard("abc", "abcd")
    }

    @Test fun anAnswerToAnOlderLetterLeavesTheNewerText() {
        answer = null
        val keyboard = keyboard()
        keyboard.setComposingText("e", 1)
        keyboard.setComposingText("er", 1)
        keyboard.finishComposingText()
        write("E")
        unsettled.removeFirst()()
        assertEquals("er", edit.text.toString())
        write("ER")
        unsettled.removeFirst()()
        assertEquals("ER", edit.text.toString())
        heard("e", "er")
    }

    @Test fun aPressFindsTheWholeTextAndCanClearIt() {
        val keyboard = keyboard("hello ")
        keyboard.setComposingText("yes", 1)
        heard("hello yes")
        fields.endComposition()
        assertTrue(!marked)
        heard()
        write("")
        assertEquals("", edit.text.toString())
        heard()
    }

    @Test fun theAppHearsNothingOfTheConnectionThatSetTextCloses() {
        val keyboard = keyboard("yes")
        // Android restarts the input inside setText, which closes the connection on the old text.
        edit.setEditableFactory(object : Editable.Factory() {
            override fun newEditable(source: CharSequence): Editable {
                keyboard.closeConnection()
                return super.newEditable(source)
            }
        })
        write("YES")
        assertEquals("YES", edit.text.toString())
        heard()
    }

    @Test @Config(shadows = [Restarts::class]) fun theConnectionOutlivesAValueThatMovesTheCaret() {
        val keyboard = keyboard()
        val restarted = Shadow.extract<Restarts>(edit.context.getSystemService(InputMethodManager::class.java)).restarted
        keyboard.commitText("hello", 1)
        restarted.clear()
        write("")
        assertEquals("A restart drops the letters on their way", emptyList<View>(), restarted)
        keyboard.commitText("t", 1)
        assertEquals("t", edit.text.toString())
        heard("hello", "t")
        // The caret stays, so only a restart tells the keyboard that the text is another.
        write("T")
        assertEquals(listOf<View>(edit), restarted)
    }

    @Test fun aValueThatMovesTheCaretKeepsNoPastedStyleAndNoRuleOfTheKeyboard() {
        keyboard("ab")
        edit.text!!.setSpan(StyleSpan(Typeface.BOLD), 0, 2, Spanned.SPAN_INCLUSIVE_INCLUSIVE)
        edit.keyListener = DigitsKeyListener.getInstance("0123456789")
        write("\$1,200")
        assertEquals("\$1,200", edit.text.toString())
        assertEquals(6, edit.selectionEnd)
        assertEquals(0, edit.text!!.getSpans(0, 6, StyleSpan::class.java).size)
        edit.append("x3")
        assertEquals("\$1,2003", edit.text.toString())
    }

    @Test @Config(shadows = [Restarts::class]) fun theKeyboardForgetsTheWordThatASubmitEnds() {
        field.flags = field.flags or FLAG_FIELD_SUBMIT
        val keyboard = keyboard()
        val restarted = Shadow.extract<Restarts>(edit.context.getSystemService(InputMethodManager::class.java)).restarted
        for (batch in listOf(false, true)) {
            edit.selectAll()
            keyboard.setComposingText("yes", 1)
            restarted.clear()
            if (batch) keyboard.beginBatchEdit()
            keyboard.performEditorAction(EditorInfo.IME_ACTION_DONE)
            if (batch) keyboard.endBatchEdit()
            shadowOf(Looper.getMainLooper()).idle()
            assertEquals("submit yes", sent.last())
            assertEquals(listOf<View>(edit), restarted)
            // Without a marked word the keyboard keeps its state.
            keyboard.performEditorAction(EditorInfo.IME_ACTION_DONE)
            shadowOf(Looper.getMainLooper()).idle()
            assertEquals(1, restarted.size)
        }
    }

    @Test fun aLineBreakFromTheKeyboardIsReturnInAnInput() {
        field.flags = field.flags or FLAG_FIELD_SUBMIT
        val keyboard = keyboard("yes")
        edit.selectAll()
        keyboard.commitText("\n", 1)
        shadowOf(Looper.getMainLooper()).idle()
        heard("submit yes")
        assertEquals("yes", edit.text.toString())
        assertEquals(0 to 3, edit.selectionStart to edit.selectionEnd)
        if (Build.VERSION.SDK_INT < 33) return
        keyboard.commitText("\n", 1, null)
        shadowOf(Looper.getMainLooper()).idle()
        heard("submit yes")
    }

    @Test fun aLineBreakFromTheKeyboardIsTextInATextarea() {
        field.flags = field.flags or FLAG_FIELD_MULTILINE
        keyboard("yes").commitText("\n", 1)
        shadowOf(Looper.getMainLooper()).idle()
        heard("yes\n")
    }

    /** The keyboard need not finish the composition when the field is left. */
    private fun leave(how: () -> Unit) {
        answer = { it.uppercase() }
        val keyboard = keyboard()
        keyboard.setComposingText("yes", 1)
        assertEquals("yes", edit.text.toString())
        val view = edit
        how()
        assertEquals("YES", view.text.toString())
        assertTrue(BaseInputConnection.getComposingSpanStart(view.text) < 0)
        keyboard.finishComposingText()
        assertEquals("YES", view.text.toString())
        heard("yes")
    }

    @Test fun anotherValueAppliesWhenTheFieldLosesTheFocus() = leave { edit.clearFocus() }

    @Test fun anotherValueAppliesWhenAnotherWindowOrAppComesToTheFront() = leave { controller.windowFocusChanged(false) }

    @Test fun anotherValueAppliesWhenTheFieldLeavesThePage() = leave { fields.destroy() }

    @Test fun aPressEndsTheCompositionBeforeTheAppHearsIt() = press { dispatchPressOnOwner(1, 7, 1) }

    @Test fun soDoesAPressWithItsDetail() = press { dispatchGestureCommitOnOwner(canvasView, 1, 7, 1, ACTIVATE, "") }

    private fun press(how: ExactActivity.() -> Unit) {
        val owned = Robolectric.buildActivity(ExactActivity::class.java).get()
        val images = ImageStore(owned, owned.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
        owned.canvasView = ExactCanvasView(
            owned, owned.scene, TextMeasurer(1f), images, ExactVectorRenderer(owned.assets), ExactThemeState(),
            { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
        )
        ReflectionHelpers.setField(owned, "fieldHost", fields)
        leave { owned.how() }
        images.shutdown()
    }

    @Test fun anEditThatLeavingSendsIsNoLongerMarked() {
        fields.onCompletion = FieldDispatch { _, _, gen, completion, _, settled ->
            sent += "marked ${completion.end.value}"
            settled(gen, true, false)
        }
        val keyboard = keyboard()
        // The app hears nothing while it locks the field.
        field.flags = field.flags or FLAG_FIELD_READONLY
        keyboard.setComposingText("e", 1)
        heard()
        field.flags = field.flags and FLAG_FIELD_READONLY.inv()
        edit.clearFocus()
        heard("e")
    }

    @Test fun anInnerEditDoesNotEndTheOneAroundIt() {
        answer = { it.uppercase() }
        keyboard()
        edit.onBeginBatchEdit()
        edit.onBeginBatchEdit()
        edit.append("e")
        edit.onEndBatchEdit()
        assertEquals("e", edit.text.toString())
        edit.onEndBatchEdit()
        assertEquals("E", edit.text.toString())
        heard("e")
    }

    @Test fun theLimitCutsTheMarkedWordAtItsEnd() {
        assumeTrue(FIELD_LENGTH)
        val limited = ByteBuffer.wrap(ByteArray(13)).put(0, 9).putInt(1, 4)
        field.fieldHints = limited.readLimitedField()
        val keyboard = keyboard("ab")
        keyboard.setComposingText("cde", 1)
        assertEquals("abcde", edit.text.toString())
        fields.endComposition()
        assertEquals("abcd", edit.text.toString())
        heard("abcde", "abcd")
    }

    @Test fun aPasswordStaysHiddenWhileItIsMarked() {
        field.fieldHints = FieldHints(SECURE_BIT, 0)
        keyboard().setComposingText("s", 1)
        heard("hidden s")
    }

    @Test fun aFieldThatReadsOnlyChangesSendsNoProvisionalText() {
        field.flags = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_CHANGE
        val keyboard = keyboard()
        keyboard.setComposingText("e", 1)
        fields.endComposition()
        heard()
        edit.clearFocus()
        heard("e")
    }
}
