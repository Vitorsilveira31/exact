package exact.android

import android.app.Activity
import android.os.Looper
import android.text.InputType
import android.view.KeyCharacterMap
import android.view.KeyEvent
import android.view.KeyEvent.*
import android.view.MotionEvent
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import exact.android.images.ImageStore
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

private const val KEYS = FLAG_FOCUSABLE or (1 shl 14)
private const val OPENS = 1 shl 8

/** A canvas and a box that take keys, above two fields. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE, qualifiers = "mdpi")
class KeySurfaceTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val heard = mutableListOf<String>()
    private val typed = mutableListOf<String>()
    private val pressed = mutableListOf<Int>()
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, id, _ -> pressed += id }, { _, _ -> },
        { _, id, _, kind, key -> if (kind == KEY) heard += "$id $key".replace('\n', '|') else pressed += id }, {},
    )
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas,
        onDispatchText = { _, _, _, value, _, _ -> typed += value },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )
    private val input = shadowOf(activity.getSystemService(InputMethodManager::class.java))
    private val screen = node(2, 0f, flags = KEYS or OPENS)
    private val box = node(3, 100f, flags = KEYS)
    private val inner = node(6, 0f, parent = 3, flags = FLAG_PRESSABLE, kind = KIND_PRESSABLE)
    private val edit get() = fields.bindings.getValue(4).view
    private var now = 0L

    init {
        node(1, 0f, parent = 0).apply { height = 400f; children = intArrayOf(2, 3, 4, 5) }
        inner.width = 40f
        box.children = intArrayOf(6)
        for (id in 4..5) {
            node(id, id * 80f - 120f, kind = KIND_FIELD)
            scene.editableIds.add(id)
        }
        scene.roots = intArrayOf(1)
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        fields.sync(darkMode = false)
        val size = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        page.measure(size, size)
        page.layout(0, 0, 400, 400)
        canvas.requestFocus()
        idle()
    }

    private fun node(id: Int, top: Float, parent: Int = 1, flags: Int = 0, kind: Int = KIND_BOX) = SceneNode(id).also {
        it.parentId = parent
        it.kind = kind
        it.flags = flags
        it.y = top
        it.width = 400f
        it.height = 80f
        scene.nodes[id] = it
    }

    private fun idle() = shadowOf(Looper.getMainLooper()).idle()

    private fun update(change: () -> Unit) {
        change()
        canvas.onSceneUpdated()
        idle()
    }

    private fun tap(x: Float, y: Float, to: Float = y) {
        now += 100
        for ((action, at) in listOf(MotionEvent.ACTION_DOWN to y, MotionEvent.ACTION_MOVE to to, MotionEvent.ACTION_UP to to)) {
            val event = MotionEvent.obtain(now, now, action, x, at, 0)
            canvas.dispatchTouchEvent(event)
            event.recycle()
        }
        idle()
    }

    /** The keyboard, then the window and then its views hear a key, as in `ExactActivity`. */
    private fun press(key: Int, meta: Int = 0, repeat: Int = 0, action: Int = ACTION_DOWN, flags: Int = 0): Boolean {
        val event = KeyEvent(1, 1, action, key, repeat, meta, KeyCharacterMap.VIRTUAL_KEYBOARD, 0, flags)
        activity.window.decorView.dispatchKeyEventPreIme(event)
        scene.releaseKey(event)
        return activity.dispatchKeyEvent(event)
    }

    private fun release(key: Int, meta: Int = 0, flags: Int = 0) = press(key, meta, action = ACTION_UP, flags = flags)

    private fun keyboard() = canvas.onCreateInputConnection(EditorInfo())!!

    /** A software key comes up as soon as it goes down. */
    private fun soft(id: Int, vararg keys: String) =
        keys.flatMap { listOf("$id $it||false|false", "$id $it||false|false|up") }

    private fun expect(why: String, vararg keys: String) = expect(why, keys.toList())

    private fun expect(why: String, keys: List<String>) {
        assertEquals(why, keys, heard)
        heard.clear()
    }

    @After fun close() {
        KeyboardWindow.insets = null
        images.shutdown()
        controller.pause().stop().destroy()
    }

    @Test fun aKeyAndAPressCarryTheLockKeysAndThePressItsPointer() {
        canvas.focusKeys(2)
        // The key map of the test double does not give capitals for Caps Lock.
        press(KEYCODE_1, META_CAPS_LOCK_ON)
        press(KEYCODE_TAB, META_CAPS_LOCK_ON or META_NUM_LOCK_ON or META_SHIFT_ON or META_SHIFT_LEFT_ON)
        press(KEYCODE_ENTER)
        expect(
            "the lock keys come before the modifiers",
            "2 CapsLock+1|Digit1|false|false", "2 CapsLock+NumLock+Shift+Tab|Tab|false|false", "2 Enter|Enter|false|false",
        )
        assertEquals("Shift+Tab\nTab", "CapsLock+NumLock+Shift+Tab\nTab".withoutLocks())
        for ((tool, meta, facts) in listOf(
            Triple(MotionEvent.TOOL_TYPE_FINGER, 0, 16),
            Triple(MotionEvent.TOOL_TYPE_MOUSE, META_CAPS_LOCK_ON, 64),
            Triple(MotionEvent.TOOL_TYPE_STYLUS, META_NUM_LOCK_ON, 160),
            Triple(MotionEvent.TOOL_TYPE_ERASER, META_SHIFT_ON, 32),
        )) {
            val tools = arrayOf(MotionEvent.PointerProperties().apply { toolType = tool })
            val points = arrayOf(MotionEvent.PointerCoords())
            val event = MotionEvent.obtain(0, 0, MotionEvent.ACTION_UP, 1, tools, points, meta, 0, 1f, 1f, 0, 0, 0, 0)
            assertEquals("tool $tool", facts, event.pressFacts(0))
            event.recycle()
        }
    }

    @Test fun aTapGivesTheElementTheKeysAndOpensItsKeyboard() {
        assertFalse(press(KEYCODE_A))
        assertFalse(canvas.onCheckIsTextEditor())
        tap(200f, 40f, to = 95f)
        expect("nothing has the keys before a tap, and a drag is no tap")
        tap(200f, 40f)
        assertTrue(input.isSoftInputVisible)
        assertTrue(press(KEYCODE_A))
        assertTrue(release(KEYCODE_A))
        expect("a key goes down and up once", "2 a|KeyA|false|false", "2 a|KeyA|false|false|up")
        tap(200f, 140f)
        assertFalse("A box has no software keyboard", input.isSoftInputVisible)
        assertFalse(canvas.onCheckIsTextEditor())
        press(KEYCODE_B)
        expect("the box", "3 b|KeyB|false|false")
        canvas.focusKeys(2)
        tap(20f, 140f)
        assertEquals(listOf(6), pressed)
        press(KEYCODE_C)
        expect("a control inside the box keeps its tap", "2 c|KeyC|false|false")
    }

    @Test fun hardwareKeysHaveTheirNamesModifiersAndRepeats() {
        canvas.focusKeys(3)
        for (key in listOf(KEYCODE_ESCAPE, KEYCODE_TAB, KEYCODE_DPAD_UP, KEYCODE_ENTER, KEYCODE_SPACE, KEYCODE_F5)) {
            assertTrue(press(key))
        }
        expect(
            "named keys", "3 Escape|Escape|false|false", "3 Tab|Tab|false|false", "3 ArrowUp|ArrowUp|false|false",
            "3 Enter|Enter|false|false", "3  |Space|false|false", "3 F5|F5|false|false",
        )
        assertTrue(press(KEYCODE_C, META_CTRL_ON or META_CTRL_LEFT_ON))
        assertTrue(press(KEYCODE_F, META_ALT_ON or META_ALT_LEFT_ON))
        assertTrue(press(KEYCODE_A, META_SHIFT_ON or META_SHIFT_LEFT_ON))
        expect(
            "chords", "3 Control+c|KeyC|false|false", "3 Alt+f|KeyF|false|false", "3 Shift+A|KeyA|false|false",
        )
        press(KEYCODE_K, META_META_ON or META_META_LEFT_ON)
        expect("a chord with Meta", "3 Meta+k|KeyK|false|false")
        for (repeat in 0..2) press(KEYCODE_DEL, repeat = repeat)
        expect(
            "a held Backspace", "3 Backspace|Backspace|false|false", "3 Backspace|Backspace|true|false",
            "3 Backspace|Backspace|true|false",
        )
    }

    @Test fun theElementThatHeardAPressHearsItsReleaseOnce() {
        val alt = META_ALT_ON or META_ALT_LEFT_ON
        canvas.focusKeys(3)
        for (repeat in 0..2) press(KEYCODE_SPACE, repeat = repeat)
        heard.clear()
        release(KEYCODE_SPACE)
        release(KEYCODE_SPACE)
        expect("one release", "3  |Space|false|false|up")
        val ways = listOf<Pair<String, () -> Unit>>(
            "the focus moved to another element" to { canvas.focusKeys(2) },
            "the focus moved to a field" to { edit.requestFocus() },
            "the element is disabled" to { update { box.flags = KEYS or FLAG_DISABLED } },
        )
        for ((why, change) in ways) {
            canvas.focusKeys(3)
            press(KEYCODE_ALT_LEFT, alt)
            heard.clear()
            change()
            release(KEYCODE_ALT_LEFT)
            expect(why, "3 Alt|AltLeft|false|false|up")
            box.flags = KEYS
        }
        canvas.focusKeys(3)
        press(KEYCODE_ALT_LEFT, alt)
        heard.clear()
        release(KEYCODE_ALT_LEFT, alt, FLAG_CANCELED)
        expect("a canceled release has no modifiers", "3 Alt|AltLeft|false|false|up")
        press(KEYCODE_ALT_LEFT, alt)
        press(KEYCODE_A, alt)
        heard.clear()
        controller.windowFocusChanged(false)
        assertEquals(setOf("3 Alt|AltLeft|false|false|up", "3 a|KeyA|false|false|up"), heard.toSet())
        heard.clear()
        release(KEYCODE_A, alt)
        release(KEYCODE_ALT_LEFT)
        expect("another window in front released both")
        controller.windowFocusChanged(true)
        press(KEYCODE_A)
        heard.clear()
        update { box.generation++ }
        release(KEYCODE_A)
        expect("the element is gone")
    }

    @Test fun aHeldKeyThatReachesAnotherElementLeavesTheFirst() {
        canvas.focusKeys(3)
        press(KEYCODE_J)
        canvas.focusKeys(2)
        press(KEYCODE_J, repeat = 1)
        release(KEYCODE_J)
        expect(
            "each press has its release", "3 j|KeyJ|false|false", "3 j|KeyJ|false|false|up", "2 j|KeyJ|true|false",
            "2 j|KeyJ|false|false|up",
        )
    }

    @Test fun aFieldHearsAHardwareKeyBeforeItTypes() {
        val field = scene.nodes.getValue(4)
        edit.requestFocus()
        press(KEYCODE_A)
        release(KEYCODE_A)
        expect("a field without a handler")
        assertEquals(listOf("a"), typed)
        field.flags = 1 shl 14
        for (repeat in 0..1) press(KEYCODE_B, repeat = repeat)
        release(KEYCODE_B)
        expect("a held key", "4 b|KeyB|false|false", "4 b|KeyB|true|false", "4 b|KeyB|false|false|up")
        assertEquals("the field types it too", "abb", typed.last())
        press(KEYCODE_DPAD_UP)
        press(KEYCODE_C)
        canvas.focusKeys(3)
        release(KEYCODE_C)
        release(KEYCODE_DPAD_UP)
        expect(
            "a release after the focus moved", "4 ArrowUp|ArrowUp|false|false", "4 c|KeyC|false|false",
            "4 c|KeyC|false|false|up", "4 ArrowUp|ArrowUp|false|false|up",
        )
        edit.requestFocus()
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        keyboard.commitText("x", 1)
        keyboard.sendKeyEvent(KeyEvent(ACTION_DOWN, KEYCODE_DEL))
        expect("software keys")
        keyboard.setComposingText("に", 1)
        press(KEYCODE_A)
        release(KEYCODE_A)
        expect("while the keyboard composes", "4 a|KeyA|false|true", "4 a|KeyA|false|false|up")
        press(KEYCODE_BACK)
        field.flags = field.flags or FLAG_DISABLED
        press(KEYCODE_A)
        expect("Back, and a disabled field")
    }

    @Test fun systemKeysStayWithAndroid() {
        canvas.focusKeys(2)
        for (key in listOf(KEYCODE_VOLUME_UP, KEYCODE_MENU, KEYCODE_BACK)) canvas.dispatchKeyEvent(KeyEvent(ACTION_DOWN, key))
        expect("Android's own keys")
    }

    @Test fun softwareKeysArriveInOrderWithoutText() {
        canvas.focusKeys(2)
        idle()
        val info = EditorInfo()
        val keyboard = canvas.onCreateInputConnection(info)!!
        assertEquals(InputType.TYPE_NULL, info.inputType)
        keyboard.deleteSurroundingText(1, 0)
        keyboard.sendKeyEvent(KeyEvent(ACTION_DOWN, KEYCODE_DEL))
        keyboard.sendKeyEvent(KeyEvent(ACTION_UP, KEYCODE_DEL))
        expect("a delete with nothing before the caret", soft(2, "Backspace", "Backspace"))
        for (letter in "ls -la") {
            // Keyboards mix the two ways to send a character.
            if (letter == 's') keyboard.sendKeyEvent(KeyEvent(ACTION_DOWN, KEYCODE_S)) else keyboard.commitText("$letter", 1)
        }
        keyboard.commitText("\n", 1)
        expect("fast typing", soft(2, "l", "s", " ", "-", "l", "a", "Enter"))
        keyboard.commitText("e\u0301👩‍👩‍👧\t", 1)
        expect("whole characters", soft(2, "e\u0301", "👩‍👩‍👧", "Tab"))
        keyboard.performEditorAction(EditorInfo.IME_ACTION_DONE)
        expect("the action key", soft(2, "Enter"))
        keyboard.setComposingText("に", 1)
        keyboard.setComposingText("日本", 1)
        expect("text that a person still composes")
        keyboard.finishComposingText()
        keyboard.finishComposingText()
        expect("the finished text, once", soft(2, "日", "本"))
        keyboard.setComposingText("日", 1)
        keyboard.commitText("火", 1)
        keyboard.finishComposingText()
        expect("the text a person chose", soft(2, "火"))
    }

    @Test fun aNewModeOpensOrClosesTheKeyboardAndKeepsTheFocus() {
        canvas.focusKeys(2)
        idle()
        assertTrue(input.isSoftInputVisible)
        update { screen.flags = KEYS }
        assertFalse(input.isSoftInputVisible)
        assertNull(canvas.onCreateInputConnection(EditorInfo()))
        press(KEYCODE_A)
        expect("a hardware key with no software keyboard", "2 a|KeyA|false|false")
        update { screen.flags = KEYS or OPENS }
        assertTrue(input.isSoftInputVisible)
        keyboard().commitText("b", 1)
        expect("the keyboard again", soft(2, "b"))
    }

    @Test fun focusAndBlurMoveTheKeysBetweenACanvasAndAField() {
        canvas.commandKeys(2, blur = false)
        idle()
        val stale = keyboard()
        fields.applyFieldCommand(4, blur = false)
        idle()
        assertTrue(edit.isFocused)
        assertTrue("The field keeps the keyboard", input.isSoftInputVisible)
        stale.commitText("x", 1)
        press(KEYCODE_A)
        expect("keys for the field")
        edit.onCreateInputConnection(EditorInfo())!!.commitText("hi", 1)
        assertEquals("ahi", typed.last())
        canvas.commandKeys(3, blur = false)
        idle()
        assertFalse(edit.isFocused)
        assertFalse("A box closes the field's keyboard", input.isSoftInputVisible)
        press(KEYCODE_A)
        release(KEYCODE_A)
        expect("keys for the box", "3 a|KeyA|false|false", "3 a|KeyA|false|false|up")
        canvas.commandKeys(2, blur = true)
        press(KEYCODE_A)
        expect("a blur of another element", "3 a|KeyA|false|false")
        canvas.commandKeys(0, blur = true)
        assertFalse(press(KEYCODE_A))
        expect("no element has the keys")
    }

    @Test fun aCanvasTakesTheKeysAfterAFormatThatWaits() {
        fields.markdown = object : MarkdownEngine() {
            override fun style(source: String) = IntArray(0)
            override fun format(source: String, start: Int, end: Int, words: String) = arrayOf("0 0 2 2", "****", "")
        }
        scene.nodes[4]!!.apply {
            flags = FLAG_FIELD_MULTILINE
            fieldHints = FieldHints(1 shl 24, 0)
        }
        fields.sync(darkMode = false)
        fields.moveFocus(canvas, 4, blur = false)
        idle()
        val batch = edit.onCreateInputConnection(EditorInfo())!!
        batch.beginBatchEdit()
        fields.inOrder(4) { fields.formatField(4, "bold\n") }
        fields.moveFocus(canvas, 3, blur = false)
        assertTrue("the canvas waits too", edit.isFocused)
        batch.endBatchEdit()
        idle()
        assertEquals("****", edit.text.toString())
        assertFalse(edit.isFocused)
        press(KEYCODE_A)
        expect("keys for the box", "3 a|KeyA|false|false")
    }

    @Test fun anElementThatIsHiddenDisabledOrInertTakesNoKeys() {
        val changes = listOf<Pair<() -> Unit, () -> Unit>>(
            { screen.flags = screen.flags or FLAG_DISABLED } to { screen.flags = KEYS or OPENS },
            { screen.height = 0f } to { screen.height = 80f },
            { screen.inert = true } to { screen.inert = false },
            { screen.generation = 1 } to { screen.generation = 0 },
            { scene.nodes -= 2 } to { scene.nodes[2] = screen },
        )
        for ((index, change) in changes.withIndex()) {
            assertTrue(canvas.focusKeys(2))
            idle()
            update(change.first)
            assertFalse("$index", input.isSoftInputVisible)
            assertFalse("$index", press(KEYCODE_A))
            if (index != 3) assertFalse("$index", canvas.focusKeys(2))
            update(change.second)
            assertFalse("$index: the keys do not come back by themselves", press(KEYCODE_A))
        }
        expect("no key was sent")
    }

    @Test fun tabMovesTheFocusOnlyFromTheElementThatHeardIt() {
        canvas.focusKeys(2)
        canvas.keys.moveOn(3, View.FOCUS_FORWARD)
        assertTrue(canvas.isFocused)
        assertEquals(2, canvas.keysNode(left = false))
        canvas.keys.moveOn(2, View.FOCUS_FORWARD)
        assertEquals("the next element with keys", 3, canvas.keysNode(left = false))
        canvas.keys.moveOn(3, View.FOCUS_FORWARD)
        idle()
        assertTrue(edit.isFocused)
    }

    @Test fun enterAndSpacePressTheElementThatHeardThem() {
        canvas.focusKeys(3)
        canvas.keys.press(3)
        assertEquals("nothing to press", emptyList<Int>(), pressed)
        update { box.flags = KEYS or FLAG_PRESSABLE; box.bgColor = -1; scene.revision++ }
        canvas.keys.press(3)
        canvas.keys.press(3, space = true)
        canvas.keys.press(2)
        assertEquals(listOf(3, 3), pressed)
        box.role = ROLE_LINK
        canvas.keys.press(3, space = true)
        assertEquals("Space presses no link", listOf(3, 3), pressed)
        update { box.y = 900f; scene.revision++ }
        canvas.keys.press(3)
        assertEquals("out of sight", listOf(3, 3, 3), pressed)
    }

    @Test fun aKeyboardWaitsForTheWindow() {
        controller.windowFocusChanged(false)
        canvas.focusKeys(2)
        idle()
        assertFalse(input.isSoftInputVisible)
        controller.windowFocusChanged(true)
        idle()
        assertTrue(input.isSoftInputVisible)
    }

    @Test @Config(shadows = [KeyboardWindow::class]) fun theKeyboardComesBackWithTheWindowThatHadItOpen() {
        fun leave(keyboard: Int, meanwhile: () -> Unit = {}): Boolean {
            canvas.focusKeys(2)
            idle()
            KeyboardWindow.show(keyboard)
            controller.windowFocusChanged(false)
            // The window of a sheet closes the keyboard.
            activity.getSystemService(InputMethodManager::class.java).hideSoftInputFromWindow(canvas.windowToken, 0)
            KeyboardWindow.show(0)
            meanwhile()
            controller.windowFocusChanged(true)
            idle()
            return input.isSoftInputVisible
        }
        assertTrue(leave(keyboard = 200))
        keyboard().commitText("a", 1)
        expect("the canvas still has the keys", soft(2, "a"))
        assertFalse("the person closed it before", leave(keyboard = 0))
        assertFalse("a box took the keys", leave(keyboard = 200) { canvas.focusKeys(3) })
        assertFalse("nothing has the keys", leave(keyboard = 200) { canvas.commandKeys(2, blur = true) })
        assertFalse("the mode changed", leave(keyboard = 200) { update { screen.flags = KEYS } })
    }

    @Test fun aScreenReaderGivesTheKeysWithADoubleTap() {
        screen.label = "Terminal"
        update { scene.axTopologyChanged = true }
        val reader = canvas.accessibilityNodeProvider
        assertTrue(reader.createAccessibilityNodeInfo(2)!!.isClickable)
        assertTrue(reader.performAction(2, AccessibilityNodeInfo.ACTION_CLICK, null))
        press(KEYCODE_A)
        expect("after the double tap", "2 a|KeyA|false|false")
    }
}
