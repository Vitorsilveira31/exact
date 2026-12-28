package exact.android

import android.app.Activity
import android.content.ClipData
import android.content.ClipboardManager
import android.os.Looper
import android.text.InputType
import android.view.KeyEvent
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.view.inputmethod.EditorInfo
import exact.android.images.ImageStore
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** An `input` with `-exact-text-axis="vertical"`: several lines on screen, one value, one submit. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class VerticalInputTest {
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
        onDispatchText = { _, _, gen, value, _, settled ->
            sent += "input $value"
            settled(gen, true, false)
        },
        onDispatchEnd = { _, _, gen, end, _, settled ->
            if (end.edit) sent += "input ${end.value}"
            if (end.submit) sent += "submit ${end.value}"
            settled(gen, true, false)
        },
        onDispatchFocus = { _, _, _, _ -> },
    )
    private val address = "https://example.com/feeds/" + "a".repeat(76)
    private val wraps = (1 shl 19) or (1 shl 6)

    private val node get() = scene.nodes.getValue(2)
    private val field get() = fields.bindings.getValue(2).view

    private fun child(id: Int, top: Float) = SceneNode(id).apply {
        parentId = 1
        kind = KIND_FIELD
        y = top
        width = 200f
        height = 60f
        scene.nodes[id] = this
        scene.editableIds.add(id)
    }

    private fun mount(flags: Int = FLAG_FIELD_SUBMIT, traits: Int = wraps, value: String = "") {
        scene.nodes[1] = SceneNode(1).apply {
            kind = KIND_BOX
            width = 400f
            height = 400f
            children = intArrayOf(2, 3)
        }
        scene.roots = intArrayOf(1)
        child(2, 0f).apply {
            this.flags = flags
            text = value
            fieldHints = FieldHints(traits, 0)
        }
        child(3, 100f)
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        lay()
        assertTrue(field.requestFocus())
        sent.clear()
    }

    private fun lay() {
        fields.sync(darkMode = false)
        val size = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        page.measure(size, size)
        page.layout(0, 0, 400, 400)
    }

    private fun heard(vararg expected: String) {
        assertEquals(expected.toList(), sent)
        sent.clear()
    }

    private fun press(code: Int = KeyEvent.KEYCODE_ENTER, meta: Int = 0, repeats: Int = 0) {
        for (repeat in 0..repeats) {
            field.dispatchKeyEvent(KeyEvent(1, 1, KeyEvent.ACTION_DOWN, code, repeat, meta))
        }
        field.dispatchKeyEvent(KeyEvent(1, 2, KeyEvent.ACTION_UP, code, 0, meta))
    }

    private fun paste(text: String) {
        val clips = activity.getSystemService(ClipboardManager::class.java)
        clips.setPrimaryClip(ClipData.newPlainText("", text))
        assertTrue(field.onTextContextMenuItem(android.R.id.paste))
    }

    @After fun close() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    @Test fun aLongAddressWrapsAndScrollsPastTheCap() {
        mount()
        paste(address)
        heard("input $address")
        lay()
        assertTrue("${field.lineCount} lines", field.lineCount > 3)
        assertEquals(0, field.scrollX)
        field.viewTreeObserver.dispatchOnPreDraw()
        assertTrue(field.canScrollVertically(-1))
        field.setSelection(0)
        field.bringPointIntoView(0)
        assertEquals(0, field.scrollY)
        assertTrue(field.canScrollVertically(1))
        val narrow = field.lineCount
        node.width = 390f
        lay()
        assertTrue("${field.lineCount} of $narrow lines", field.lineCount < narrow)
        assertEquals(address, field.text.toString())
        heard()
    }

    @Test fun doneSubmitsTheWholeValueOnce() {
        mount(value = address)
        val info = EditorInfo()
        val keyboard = field.onCreateInputConnection(info)!!
        assertEquals(EditorInfo.IME_ACTION_DONE, info.imeOptions and EditorInfo.IME_MASK_ACTION)
        assertEquals(0, info.imeOptions and EditorInfo.IME_FLAG_NO_ENTER_ACTION)
        assertEquals(0, info.inputType and InputType.TYPE_TEXT_FLAG_MULTI_LINE)
        keyboard.performEditorAction(EditorInfo.IME_ACTION_DONE)
        heard("submit $address")
        val node = AccessibilityNodeInfo.obtain()
        field.onInitializeAccessibilityNodeInfo(node)
        assertFalse(node.isMultiLine)
        assertTrue(node.isEditable)
        assertEquals("android.widget.EditText", node.className)
    }

    @Test fun returnSubmitsOnceAndTypesNoLine() {
        mount(value = "one")
        field.selectAll()
        press(repeats = 2)
        heard("submit one")
        press(KeyEvent.KEYCODE_NUMPAD_ENTER)
        heard("submit one")
        press(meta = KeyEvent.META_SHIFT_ON or KeyEvent.META_SHIFT_LEFT_ON)
        heard("submit one")
        assertEquals("one", field.text.toString())
    }

    @Test fun returnWithoutSubmitMovesToTheNextField() {
        mount(flags = 0, value = "one")
        field.selectAll()
        press()
        heard()
        assertEquals("one", field.text.toString())
        assertTrue(fields.bindings.getValue(3).view.isFocused)
    }

    @Test fun aCandidateIsAcceptedWithoutASubmit() {
        mount()
        val keyboard = field.onCreateInputConnection(EditorInfo())!!
        keyboard.setComposingText("かな", 1)
        heard("input かな")
        keyboard.commitText("仮名", 1)
        heard("input 仮名")
        keyboard.performEditorAction(EditorInfo.IME_ACTION_DONE)
        heard("submit 仮名")
        // Gboard sends this for Enter on a number pad.
        keyboard.commitText("\n", 1)
        shadowOf(Looper.getMainLooper()).idle()
        heard("submit 仮名")
    }

    @Test fun lineBreaksNeverReachTheValue() {
        mount(value = "a\nb")
        assertEquals("ab", field.text.toString())
        lay()
        field.setSelection(1)
        heard()
        paste("x\r\ny\n")
        heard("input axyb")
        node.fieldHints = FieldHints(wraps, 0).apply { maxLength = 6 }
        lay()
        paste("1\n234")
        heard("input axy12b")
    }

    @Test fun aNumberPadWrapsToo() {
        mount(traits = wraps or (2 shl 3), value = "1".repeat(100))
        assertTrue(field.lineCount > 1)
        press()
        heard("submit ${"1".repeat(100)}")
    }

    @Test fun aReusedEditorKeepsTheLinesOfATextarea() {
        mount(value = "one")
        node.generation = 1
        node.flags = FLAG_FIELD_MULTILINE
        node.fieldHints = FieldHints(1 shl 19, 0)
        node.text = "first\nsecond\r\nthird"
        lay()
        assertEquals("first\nsecond\r\nthird", field.text.toString())
        field.setSelection(field.length())
        press()
        heard("input first\nsecond\r\nthird\n")
        node.generation = 2
        node.flags = FLAG_FIELD_SUBMIT
        node.fieldHints = FieldHints(wraps, 0)
        node.text = "first\nsecond\r\nthird"
        lay()
        assertEquals("firstsecondthird", field.text.toString())
        heard()
        field.append("!\n")
        heard("input firstsecondthird!")
    }

    @Test fun aReusedEditorBecomesTheNextElement() {
        mount(value = address)
        lay()
        field.scrollTo(0, 20)
        node.generation = 1
        node.fieldHints = FieldHints(1 shl 6, 0)
        node.text = "plain"
        lay()
        assertTrue(field.isSingleLine)
        assertFalse(field.isVertical)
        assertEquals(0, field.scrollY)
        press()
        heard("submit plain")
        node.generation = 2
        node.flags = FLAG_FIELD_MULTILINE or FLAG_FIELD_SUBMIT
        node.fieldHints = FieldHints(1 shl 19, 0)
        node.text = "area"
        lay()
        field.setSelection(4)
        press()
        heard("input area\n")
        node.generation = 3
        node.flags = FLAG_FIELD_SUBMIT
        node.fieldHints = FieldHints(wraps, 0)
        node.text = "again"
        lay()
        assertTrue(field.isVertical)
        press()
        heard("submit again")
    }
}
