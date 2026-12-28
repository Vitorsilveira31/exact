package exact.android

import android.app.Activity
import android.os.Parcelable
import android.os.SystemClock
import android.util.SparseArray
import android.view.KeyEvent
import android.view.View
import android.view.inputmethod.EditorInfo
import exact.android.images.ImageStore
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** Every key map types a line break for each Enter. Robolectric's has the main one alone. */
private class EnterKey(time: Long, action: Int, code: Int, repeat: Int = 0, meta: Int = 0) :
    KeyEvent(time, time, action, code, repeat, meta) {
    override fun getUnicodeChar(meta: Int) = '\n'.code
}

/** On Enter a keyboard writes the last word again in one batch, and then sends the key itself. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class FieldBatchTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val sent = ArrayList<String>()
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas,
        onDispatchText = { id, _, _, value, _, _ -> sent += "$id=$value" },
        onDispatchEnd = { id, _, _, end, _, _ -> sent += "$id submits ${end.value.takeIf { _ -> end.edit }}" }, onDispatchFocus = { _, _, _, _ -> },
    )

    private fun field(id: Int, what: Int = 0) {
        scene.nodes[id] = SceneNode(id).apply {
            parentId = 1
            kind = KIND_FIELD
            flags = what
            y = id * 40f
            width = 200f
            height = 40f
        }
        scene.editableIds.add(id)
    }

    private fun edit(id: Int) = fields.bindings.getValue(id).view

    private fun mount(first: Int = 0, second: Int = 0) {
        val box = SceneNode(1)
        box.kind = KIND_BOX
        box.width = 200f
        box.height = 400f
        scene.nodes[1] = box
        scene.roots = intArrayOf(1)
        field(2, first)
        field(3, second)
        field(4)
        box.children = intArrayOf(2, 3, 4)
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        fields.sync(darkMode = false)
        // Android looks for the next field by its place on the screen.
        val size = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        page.measure(size, size)
        page.layout(0, 0, 400, 400)
        assertTrue(edit(2).requestFocus())
    }

    private fun enter(id: Int, action: Int, pressed: Long, repeat: Int = 0) = edit(id).dispatchKeyEvent(
        KeyEvent(pressed, SystemClock.uptimeMillis(), action, KeyEvent.KEYCODE_ENTER, repeat),
    )

    private fun press(id: Int, pressed: Long, repeat: Int = 0) = enter(id, KeyEvent.ACTION_DOWN, pressed, repeat)

    private fun release(id: Int, pressed: Long) = enter(id, KeyEvent.ACTION_UP, pressed)

    @After fun close() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    @Test fun aBatchThatLosesTheFocusIsUndone() = cutBatch(0)

    @Test fun aTextareaUndoesItToo() = cutBatch(FLAG_FIELD_MULTILINE)

    /** A keyboard with an undo of its own knows a field by `EditorInfo.fieldId`. Android takes it from the id of the view. */
    @Test fun aKeyboardCanTellTheFieldsApart() {
        mount()
        val ids = listOf(2, 3, 4).map { edit(it).id }.filter { it != View.NO_ID }
        assertEquals("Undo in one field would write the text of another", 3, ids.toSet().size)
        scene.nodes.getValue(3).generation++
        fields.sync(darkMode = false)
        assertTrue("Undo in a view that another field took over would write the text of the first", edit(3).id !in ids)
        edit(2).setText("secret")
        val saved = SparseArray<Parcelable>()
        page.saveHierarchyState(saved)
        assertTrue("Android would save the text and give it to another field", listOf(2, 3, 4).none { saved.indexOfKey(edit(it).id) >= 0 })
    }

    @Test fun aSelectTextCommandSelectsTheFieldThatHadTheFocusAndANewOne() {
        mount()
        edit(2).setText("Draft")
        edit(3).setText("Final")
        fields.applyFieldCommand(2, blur = false)
        assertEquals("A focus leaves the selection alone", 0 to 0, edit(2).selectionStart to edit(2).selectionEnd)
        fun selectText(id: Int) {
            fields.applyFieldCommand(id, blur = false)
            fields.selectRange(id, 0, Int.MAX_VALUE)
        }
        for (id in listOf(2, 3)) {
            selectText(id)
            assertTrue(edit(id).isFocused)
            assertEquals(0 to 5, edit(id).selectionStart to edit(id).selectionEnd)
        }
        scene.nodes.getValue(2).inert = true
        selectText(2)
        assertTrue("An inert field takes no focus", edit(3).isFocused)
    }

    private fun cutBatch(what: Int) {
        mount(what)
        val keyboard = edit(2).onCreateInputConnection(EditorInfo())!!
        keyboard.commitText("bella", 1)
        assertEquals(listOf("2=bella"), sent)
        keyboard.beginBatchEdit()
        keyboard.deleteSurroundingText(5, 0)
        assertTrue(edit(3).requestFocus())
        keyboard.commitText("Bella", 1)
        keyboard.endBatchEdit()
        keyboard.closeConnection()
        assertEquals("bella", edit(2).text.toString())
        assertEquals("Only whole edits leave the field", listOf("2=bella"), sent)
    }

    @Test fun aReleaseOfEnterLeavesTheFocusToSubmit() {
        mount(FLAG_FIELD_SUBMIT)
        val pressed = SystemClock.uptimeMillis()
        press(2, pressed)
        release(2, pressed)
        assertTrue("The release moved the focus before the submit", edit(2).isFocused)
        assertTrue(edit(3).requestFocus())
        press(3, pressed, repeat = 1)
        release(3, pressed)
        assertTrue("A press in another field moved the focus on", edit(3).isFocused)
        press(3, pressed + 1)
        release(3, pressed + 1)
        assertTrue("Enter goes on from a field without a submit", edit(4).isFocused)
    }

    @Test fun aReleaseBeforeItsPressMovesTheFocusOnceAndSubmitsNothing() {
        mount(0, FLAG_FIELD_SUBMIT)
        val keyboard = edit(2).onCreateInputConnection(EditorInfo())!!
        keyboard.commitText("bella", 1)
        val pressed = SystemClock.uptimeMillis()
        keyboard.beginBatchEdit()
        release(2, pressed)
        keyboard.setComposingRegion(0, 5)
        keyboard.commitText("Bella", 1)
        keyboard.endBatchEdit()
        // The keyboard passes the press on to the field that has the focus.
        press(listOf(2, 3, 4).first { edit(it).isFocused }, pressed)
        assertEquals("One Enter submitted the next field too", listOf("2=bella", "2=Bella"), sent)
        assertTrue("The press did not move the focus", edit(3).isFocused)
        press(3, pressed + 1)
        assertEquals("3 submits null", sent.last())
    }

    @Test fun aKeyboardThatSendsItsOwnEnterMovesTheFocusOnce() {
        mount(0, FLAG_FIELD_SUBMIT)
        val pressed = SystemClock.uptimeMillis()
        release(2, pressed)
        press(2, pressed + 1)
        release(2, pressed + 1)
        assertTrue(edit(3).isFocused)
        release(3, pressed)
        assertTrue(edit(3).isFocused)
        assertEquals(emptyList<String>(), sent)
    }

    @Test fun noEnterTypesALineIntoAnInput() {
        mount(FLAG_FIELD_SUBMIT, 0)
        val shift = KeyEvent.META_SHIFT_ON or KeyEvent.META_SHIFT_LEFT_ON
        var pressed = SystemClock.uptimeMillis()
        fun press(id: Int, code: Int, meta: Int) {
            pressed++
            val view = edit(id)
            for (repeat in 0..2) view.dispatchKeyEvent(EnterKey(pressed, KeyEvent.ACTION_DOWN, code, repeat, meta))
            view.dispatchKeyEvent(EnterKey(pressed, KeyEvent.ACTION_UP, code, 0, meta))
        }
        for (code in listOf(KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER)) for (meta in listOf(0, shift)) {
            val why = "${KeyEvent.keyCodeToString(code)} $meta"
            edit(2).requestFocus()
            press(2, code, meta)
            assertEquals("$why submits once", listOf("2 submits null"), sent)
            assertEquals(why, "", edit(2).text.toString())
            assertTrue(why, edit(2).isFocused)
            sent.clear()
            edit(3).requestFocus()
            press(3, code, meta)
            assertEquals(why, "", edit(3).text.toString())
            assertEquals("$why submits nothing", emptyList<String>(), sent)
            assertTrue("$why goes to the next field", edit(4).isFocused)
        }
    }

    @Test fun eachEnterTypesALineIntoATextarea() {
        mount(FLAG_FIELD_MULTILINE)
        for (code in listOf(KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER)) {
            for (action in 0..1) edit(2).dispatchKeyEvent(EnterKey(1, action, code))
        }
        assertEquals("\n\n", edit(2).text.toString())
    }
}
