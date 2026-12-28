package exact.android

import android.os.Looper
import android.view.KeyCharacterMap
import android.view.KeyEvent
import android.view.KeyEvent.*
import android.view.KeyboardShortcutGroup
import android.view.MotionEvent
import android.view.View
import android.view.Window
import android.widget.EditText
import android.widget.FrameLayout
import androidx.test.platform.app.InstrumentationRegistry
import dev.exact.shell.ExactWorldSurface
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.CountDownLatch
import java.util.concurrent.atomic.AtomicInteger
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
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements
import org.robolectric.shadow.api.Shadow
import org.robolectric.util.ReflectionHelpers

private const val CTRL = META_CTRL_ON or META_CTRL_LEFT_ON
private const val SHIFTED = META_SHIFT_ON or META_SHIFT_LEFT_ON
private const val ALTED = META_ALT_ON or META_ALT_LEFT_ON
private const val TAKES_KEYS = FLAG_FOCUSABLE or (1 shl 14)

/** A game that takes every key. */
@Implements(ExactWorldSurface::class)
class ShadowGame {
    val heard = mutableListOf<String>()

    @Implementation fun dispatchKeyEvent(event: KeyEvent) = heard.add("${event.keyCode} ${event.action}")
}

/** A key of a layout where Alt types [alted]. */
private class LayoutKey(key: Int, meta: Int, private val alted: Char) :
    KeyEvent(1, 1, ACTION_DOWN, key, 0, meta, KeyCharacterMap.VIRTUAL_KEYBOARD, 0) {
    override fun getUnicodeChar(meta: Int) =
        if (meta and META_ALT_ON != 0) alted.code else super.getUnicodeChar(meta)
}

/** Buttons with `aria-keyshortcuts` on a page with a field and a canvas that takes keys, and in a dialog. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE, qualifiers = "mdpi")
class ShortcutsTest {
    private val activity = Robolectric.buildActivity(ExactActivity::class.java).get()
    private val scene = activity.scene
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val measurer = TextMeasurer(1f)
    private val vectors = ExactVectorRenderer(activity.assets)
    private val theme = ExactThemeState()
    private val owner = OwnerGate("ShortcutsTest")
    private val closes = AtomicInteger()
    private val pressed = mutableListOf<Int>()
    private val heard = mutableListOf<String>()
    private val press: (Long, Int, Int) -> Unit = { _, id, _ -> pressed += id }
    private val page = ExactCanvasView(
        activity, scene, measurer, images, vectors, theme, press, { _, _ -> },
        { _, id, _, _, key -> heard += "$id ${key.substringBefore('\n')}${if (key.endsWith("up")) " up" else ""}" }, {},
    )
    private val edit = EditText(activity)
    private val dialogs = ExactDialogHost(
        activity, scene, measurer, images, vectors, theme, owner,
        handleProvider = { closes.incrementAndGet(); 0L }, nowMsProvider = { 0L }, onDrainOwner = {}, onPress = press,
        onScrollReport = { _, _, _ -> }, onGestureCommit = { _, _, id, _, kind, _ -> heard += "$id $kind" },
        onCreateSheetFieldHost = { root, canvas, active ->
            ExactFieldHost(
                activity, activity.packageName, root, scene, canvas, isSurfaceActive = active,
                onDispatchText = { _, _, _, _, _, _ -> }, onDispatchEnd = { _, _, _, _, _, _ -> },
                onDispatchFocus = { _, _, _, _ -> },
            )
        },
        onSheetLocalScroll = {}, hostCanvas = { page },
    )
    private val save = button(2, "Save", Chord(2, "s"), Chord(2, "enter"))
    private val good = button(3, "Good", Chord(0, " "), Chord(0, "g"))
    private val next = button(4, "Next", Chord(0, "arrowright"))
    private val help = button(5, "Help", Chord(0, "?"), Chord(0, "escape"))
    private val again = button(6, "Again", Chord(3, "s"), Chord(4, "arrowleft"))
    private val screen = node(7, 1, TAKES_KEYS)
    private val done = button(11, "Done", Chord(2, "s"), Chord(0, "arrowleft"), parent = 10)

    init {
        node(1, 0, 0).children = intArrayOf(2, 3, 4, 5, 6, 7, 10)
        node(10, 1, FLAG_DIALOG_ROOT).children = intArrayOf(11)
        scene.roots = intArrayOf(1)
        activity.dialogHost = dialogs
        dialogs.onActivityActiveChanged(true)
        activity.setContentView(FrameLayout(activity).apply {
            addView(page)
            addView(edit)
        })
        val size = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        activity.window.decorView.run {
            measure(size, size)
            layout(0, 0, 400, 400)
        }
        page.requestFocus()
    }

    private fun node(id: Int, parent: Int, what: Int) = SceneNode(id).also {
        it.parentId = parent
        it.flags = what
        it.y = id * 10f
        it.width = 100f
        it.height = 10f
        scene.nodes[id] = it
    }

    private fun button(id: Int, name: String, vararg chords: Chord, parent: Int = 1) = node(id, parent, FLAG_PRESSABLE).also {
        it.label = name
        scene.shortcuts[it] = chords.toList()
    }

    private fun send(window: Window, key: Int, meta: Int = 0, repeat: Int = 0): Boolean {
        val down = KeyEvent(1, 1, ACTION_DOWN, key, repeat, meta, KeyCharacterMap.VIRTUAL_KEYBOARD, 0)
        // As `ExactActivity` does before the focused view hears the key.
        return scene.pressShortcut(window, down, dialogs, press) || window.superDispatchKeyEvent(down)
    }

    private fun key(key: Int, meta: Int = 0, repeat: Int = 0) = send(activity.window, key, meta, repeat)

    private fun expect(why: String, vararg ids: Int) {
        assertEquals(why, ids.toList(), pressed)
        pressed.clear()
    }

    private fun show(open: Int, closedby: Int = 2, kind: Int = 1) {
        val tail = ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
        tail.putInt(ExactDialogHost.DIALOG_TAIL_MAGIC).putInt(1).putInt(10).putInt(0)
        tail.put(kind.toByte()).put(1).put(closedby.toByte()).put(open.toByte()).put(GRABBER_AUTO.toByte()).putInt(0)
        tail.put(0) // no backdrop
        repeat(4) { tail.putInt(0) }
        if (open != 0) tail.putInt(1).putInt(10) else tail.putInt(0)
        tail.flip()
        dialogs.applyTail(tail)
        dialogs.sync(false, commands = null)
        shadowOf(Looper.getMainLooper()).idle()
    }

    @After fun close() {
        show(open = 0)
        images.shutdown()
    }

    @Test fun aKeyPressesTheButtonThatNamesIt() {
        assertTrue(key(KEYCODE_S, CTRL) && key(KEYCODE_SPACE) && key(KEYCODE_DPAD_RIGHT) && key(KEYCODE_G))
        expect("each button", 2, 3, 4, 3)
        key(KEYCODE_S, CTRL or SHIFTED)
        key(KEYCODE_DPAD_LEFT, ALTED)
        expect("the modifiers count", 6, 6)
        key(KEYCODE_SLASH, SHIFTED)
        key(KEYCODE_ESCAPE)
        expect("a character that needs Shift", 5, 5)
        key(KEYCODE_G, META_CAPS_LOCK_ON)
        expect("Caps Lock", 3)
        for ((other, meta) in listOf(
            KEYCODE_S to 0, KEYCODE_G to SHIFTED, KEYCODE_SLASH to 0, KEYCODE_DPAD_RIGHT to CTRL, KEYCODE_TAB to 0,
            KEYCODE_BACK to 0, KEYCODE_S to (META_META_ON or META_META_LEFT_ON), KEYCODE_VOLUME_UP to 0,
        )) assertFalse("$other $meta", key(other, meta) && other != KEYCODE_BACK)
        expect("other keys stay with Android")
    }

    @Test fun aModifierIsExcusedOnlyIfItTypesTheCharacter() {
        scene.shortcuts[save] = listOf(Chord(0, "1"), Chord(2, "1"), Chord(0, "/"), Chord(0, "?"))
        scene.shortcuts[next] = listOf(Chord(4, "1"))
        fun press(key: Int, meta: Int, alted: Char) =
            scene.pressShortcut(activity.window, LayoutKey(key, meta, alted), dialogs, press)
        assertTrue(press(KEYCODE_1, ALTED, '1'))
        expect("the button that names Alt", 4)
        assertFalse(press(KEYCODE_1, CTRL or ALTED, '1'))
        assertFalse(press(KEYCODE_SLASH, ALTED, '/'))
        assertFalse("Shift types it without Alt", press(KEYCODE_SLASH, SHIFTED or ALTED, '?'))
        for (key in listOf(KEYCODE_1 to (CTRL or ALTED), KEYCODE_SLASH to ALTED)) assertFalse(key(key.first, key.second))
        expect("Alt that types nothing else is a part of the chord")
        assertTrue(press(KEYCODE_Q, ALTED, '/') && press(KEYCODE_Q, CTRL or ALTED, '1'))
        expect("a layout where Alt types the character", 2, 2)
    }

    @Test
    @Config(shadows = [ShadowGame::class], instrumentedPackages = ["dev.exact.shell"])
    fun aGameHearsNoPartOfAKeyThatPressedAButton() {
        val surface = Shadow.newInstanceOf(ExactWorldSurface::class.java)
        ReflectionHelpers.setField(ReflectionHelpers.getField<Any>(activity, "worldHost"), "surface", surface)
        activity.canvasView = page
        val game = Shadow.extract<ShadowGame>(surface)
        fun send(key: Int, action: Int, repeat: Int = 0, flags: Int = 0) =
            assertTrue(activity.dispatchKeyEvent(KeyEvent(1, 1, action, key, repeat, 0, KeyCharacterMap.VIRTUAL_KEYBOARD, 0, flags)))
        send(KEYCODE_G, ACTION_DOWN)
        // The press can remove the button, and a window that closes hears a canceled release first.
        val chords = scene.shortcuts.remove(good)!!
        send(KEYCODE_G, ACTION_DOWN, repeat = 1)
        send(KEYCODE_G, ACTION_UP, flags = FLAG_CANCELED)
        send(KEYCODE_G, ACTION_UP)
        assertEquals(emptyList<String>(), game.heard)
        send(KEYCODE_G, ACTION_DOWN)
        send(KEYCODE_G, ACTION_UP)
        assertEquals("a key that presses nothing", listOf("$KEYCODE_G $ACTION_DOWN", "$KEYCODE_G $ACTION_UP"), game.heard)
        // The release went to another app.
        game.heard.clear()
        scene.shortcuts[good] = chords
        send(KEYCODE_G, ACTION_DOWN)
        scene.shortcuts.remove(good)
        send(KEYCODE_G, ACTION_DOWN)
        send(KEYCODE_G, ACTION_UP)
        assertEquals(listOf("$KEYCODE_G $ACTION_DOWN", "$KEYCODE_G $ACTION_UP"), game.heard)
    }

    @Test fun aHeldKeyPressesOnce() {
        for (repeat in 0..3) assertTrue(key(KEYCODE_DPAD_RIGHT, repeat = repeat))
        expect("one press", 4)
    }

    @Test fun aFieldKeepsTheKeysThatEditIt() {
        assertTrue(edit.requestFocus())
        scene.shortcuts[next] = listOf(
            Chord(0, "arrowright"), Chord(0, "enter"), Chord(2, "a"), Chord(2, "z"), Chord(2, "arrowleft"), Chord(0, "tab"),
        )
        for (typed in listOf(KEYCODE_G, KEYCODE_SPACE, KEYCODE_DPAD_RIGHT, KEYCODE_ENTER, KEYCODE_TAB)) key(typed)
        key(KEYCODE_SLASH, SHIFTED)
        for (edits in listOf(KEYCODE_A, KEYCODE_Z, KEYCODE_DPAD_LEFT)) key(edits, CTRL)
        expect("the field's own keys")
        assertEquals("g ", edit.text.toString().substring(0, 2))
        assertTrue("?" in edit.text)
        assertTrue(key(KEYCODE_S, CTRL) && key(KEYCODE_ENTER, CTRL) && key(KEYCODE_ESCAPE))
        expect("chords that no field uses", 2, 2, 5)
    }

    @Test fun aFocusedCanvasHearsAKeyFirst() {
        page.focusKeys(7)
        assertTrue(key(KEYCODE_DPAD_RIGHT) && key(KEYCODE_S, CTRL))
        assertEquals(listOf("7 ArrowRight", "7 Control+s"), heard)
        expect("the canvas has the keys")
        page.commandKeys(7, blur = true)
        key(KEYCODE_DPAD_RIGHT)
        expect("no element has the keys", 4)
    }

    @Test fun onlyAButtonThatAPersonCanPressHearsItsKey() {
        val flags = next.flags
        for (hide in listOf<() -> Unit>(
            { next.flags = flags or FLAG_DISABLED }, { next.flags = flags or FLAG_COVERED }, { next.flags = 0 },
            { next.inert = true }, { next.opacity = 0f }, { next.width = 0f; next.height = 0f },
        )) {
            hide()
            assertFalse(key(KEYCODE_DPAD_RIGHT))
            next.flags = flags
            next.inert = false
            next.opacity = 1f
            next.width = 100f
        }
        expect("no button")
        scene.shortcuts[help] = listOf(Chord(2, "s"))
        key(KEYCODE_S, CTRL)
        save.flags = save.flags or FLAG_DISABLED
        key(KEYCODE_S, CTRL)
        expect("the first button on the page that can be pressed", 2, 5)
    }

    @Test fun aDialogHasTheKeysWhileItIsOpen() {
        assertFalse(key(KEYCODE_DPAD_LEFT))
        expect("a closed dialog")
        // A window that opens in touch mode has no focus of its own.
        InstrumentationRegistry.getInstrumentation().setInTouchMode(true)
        show(open = 1)
        val window = dialogs.topWindow()!!
        assertTrue("an arrow key would be spent on the focus", window.currentFocus is ExactCanvasView)
        fun dialog(key: Int, meta: Int = 0) = dialogs.topWindow()!!.callback.dispatchKeyEvent(
            KeyEvent(1, 1, ACTION_DOWN, key, 0, meta, KeyCharacterMap.VIRTUAL_KEYBOARD, 0),
        )
        assertTrue(dialog(KEYCODE_S, CTRL) && dialog(KEYCODE_DPAD_LEFT))
        expect("the button of the dialog", 11, 11)
        assertFalse(dialog(KEYCODE_DPAD_RIGHT))
        expect("the page behind it")
        show(open = 2)
        dialog(KEYCODE_DPAD_RIGHT)
        dialog(KEYCODE_S, CTRL)
        expect("the page behind a popover has the keys that the popover leaves", 4, 11)
        show(open = 0)
        show(open = 1, kind = 0)
        dialog(KEYCODE_S, CTRL)
        expect("the button of an alert", 11)
    }

    @Test fun theFieldOfAnAlertHearsItsKeysAndThenAChordPressesItsButton() {
        activity.canvasView = page
        node(12, 10, 1 shl 14).kind = KIND_FIELD
        scene.nodes.getValue(10).children = intArrayOf(11, 12)
        scene.editableIds.add(12)
        show(open = 1, kind = 0)
        val window = dialogs.topWindow()!!
        val field = dialogs.presented.getValue(10).sheetFieldHost!!.bindings.getValue(12).view
        assertTrue(field.requestFocus())
        fun send(action: Int, key: Int, meta: Int = 0) {
            val event = KeyEvent(1, 1, action, key, 0, meta, KeyCharacterMap.VIRTUAL_KEYBOARD, 0)
            window.decorView.dispatchKeyEventPreIme(event)
            window.callback.dispatchKeyEvent(event)
        }
        send(ACTION_DOWN, KEYCODE_X)
        send(ACTION_UP, KEYCODE_X)
        send(ACTION_DOWN, KEYCODE_S, CTRL)
        send(ACTION_UP, KEYCODE_S, CTRL)
        assertEquals(listOf("12 x", "12 x up", "12 Control+s", "12 Control+s up"), heard)
        expect("the button that names the chord", 11)
        send(ACTION_DOWN, KEYCODE_ALT_LEFT, ALTED)
        heard.clear()
        window.decorView.dispatchWindowFocusChanged(false)
        assertEquals("another app is in front", listOf("12 Alt up"), heard)
    }

    @Test fun aKeyThatIsDownWhileASheetOpensComesUpOnThePageAlone() {
        activity.canvasView = page
        fun event(action: Int, repeat: Int = 0, flags: Int = 0) =
            KeyEvent(1, 1, action, KEYCODE_ENTER, repeat, 0, KeyCharacterMap.VIRTUAL_KEYBOARD, 0, flags)
        page.focusKeys(7)
        activity.dispatchKeyEvent(event(ACTION_DOWN))
        assertEquals(listOf("7 Enter"), heard)
        show(open = 1)
        val sheet = dialogs.topWindow()!!.callback
        activity.dispatchKeyEvent(event(ACTION_UP, flags = FLAG_CANCELED))
        sheet.dispatchKeyEvent(event(ACTION_DOWN, repeat = 1))
        sheet.dispatchKeyEvent(event(ACTION_UP))
        assertEquals(listOf("7 Enter", "7 Enter up"), heard)
        expect("the button of the sheet")
        // Without the canceled release, the window of the sheet hears the only one.
        show(open = 0)
        heard.clear()
        page.focusKeys(7)
        activity.dispatchKeyEvent(event(ACTION_DOWN))
        show(open = 1)
        dialogs.topWindow()!!.callback.dispatchKeyEvent(event(ACTION_UP))
        assertEquals(listOf("7 Enter", "7 Enter up"), heard)
    }

    @Test fun escapeClosesWhatIsInFront() {
        fun closed(): Int {
            CountDownLatch(1).run { owner.post(::countDown); await() }
            return closes.get()
        }
        fun escape(vararg actions: Int, meta: Int = 0): Int {
            val before = closed()
            for (action in actions) dialogs.topWindow()!!.callback.dispatchKeyEvent(
                KeyEvent(1, 1, action, KEYCODE_ESCAPE, 0, meta, KeyCharacterMap.VIRTUAL_KEYBOARD, 0),
            )
            return closed() - before
        }
        for (open in 1..2) {
            show(open)
            assertEquals("a press that another window heard", 0, escape(ACTION_UP))
            assertEquals("Shift+Escape", 0, escape(ACTION_DOWN, ACTION_UP, meta = SHIFTED))
            assertEquals(1, escape(ACTION_DOWN, ACTION_UP))
            expect("the button behind it")
            show(open, closedby = 0)
            assertEquals("one that only the app closes", 0, escape(ACTION_DOWN, ACTION_UP))
            if (open == 1) expect("a modal dialog covers the button") else expect("a popover does not", 5)
            show(open = 0)
        }
        node(12, 10, TAKES_KEYS)
        scene.nodes.getValue(10).children = intArrayOf(11, 12)
        show(open = 1)
        assertTrue(dialogs.topCanvas()!!.focusKeys(12))
        assertEquals("a focused canvas has the key", 0, escape(ACTION_DOWN, ACTION_UP))
        dialogs.topCanvas()!!.commandKeys(12, blur = true)
        scene.shortcuts[done] = listOf(Chord(0, "escape"))
        assertEquals("a button in the dialog has the key", 0, escape(ACTION_DOWN, ACTION_UP))
        expect("once", 11)
    }

    /** The page can leave with the element, so the element hears its cancel before the app hears of the close. */
    @Test fun aDialogThatClosesEndsTheHoldInIt() {
        done.hearsPointer = true
        show(open = 1)
        assertTrue(dialogs.topCanvas()!!.onTouchEvent(MotionEvent.obtain(1, 1, MotionEvent.ACTION_DOWN, 5f, 115f, 0)))
        assertEquals(listOf("11 25"), heard)
        for (action in listOf(ACTION_DOWN, ACTION_UP)) dialogs.topWindow()!!.callback.dispatchKeyEvent(
            KeyEvent(1, 1, action, KEYCODE_BACK, 0, 0, KeyCharacterMap.VIRTUAL_KEYBOARD, 0),
        )
        assertEquals("pointerdown and pointercancel in scene/tables/scene.json", listOf("11 25", "11 69"), heard)
    }

    @Test fun androidListsTheShortcutsWithTheirButtons() {
        val groups = mutableListOf<KeyboardShortcutGroup>()
        next.flags = next.flags or FLAG_DISABLED
        activity.onProvideKeyboardShortcuts(groups, null, 0)
        val keys = groups.single().items.map { "${it.label} ${it.modifiers} ${if (it.keycode != 0) it.keycode else it.baseCharacter}" }
        assertEquals(
            listOf(
                "Save $META_CTRL_ON s", "Save $META_CTRL_ON $KEYCODE_ENTER", "Good 0 $KEYCODE_SPACE", "Good 0 g",
                "Help 0 ?", "Help 0 $KEYCODE_ESCAPE", "Again ${META_CTRL_ON or META_SHIFT_ON} s",
                "Again $META_ALT_ON $KEYCODE_DPAD_LEFT",
            ),
            keys,
        )
    }

    @Test fun aNodeReadsItsChords() {
        val record = ByteBuffer.allocate(32).order(ByteOrder.LITTLE_ENDIAN)
        record.put(0x27).put(2).put(2).putInt(1).put('k'.code.toByte()).put(0).putInt(1).put('/'.code.toByte()).put(0).flip()
        scene.readShortcuts(next, record)
        assertEquals("the record ends before the next one", 1, record.remaining())
        assertTrue(key(KEYCODE_K, CTRL) && key(KEYCODE_SLASH))
        expect("both chords", 4, 4)
        scene.readShortcuts(next, ByteBuffer.wrap(byteArrayOf(0)))
        assertFalse(key(KEYCODE_SLASH))
        scene.resetOnDecodeFailure()
        assertTrue("a removed node leaves nothing", scene.shortcuts.isEmpty())
    }
}
