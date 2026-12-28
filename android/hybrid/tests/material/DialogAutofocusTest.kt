package exact.android

import android.app.AlertDialog
import android.content.DialogInterface
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Insets
import android.graphics.Rect
import android.graphics.drawable.GradientDrawable
import android.os.Build
import android.os.CancellationSignal
import android.os.IBinder
import android.os.Looper
import android.view.DisplayCutout
import android.view.MotionEvent
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsAnimationControlListener
import android.view.WindowInsetsAnimationController
import android.view.WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
import android.view.WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
import android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
import android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT
import android.view.WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
import android.view.animation.Interpolator
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputMethodManager
import androidx.test.platform.app.InstrumentationRegistry
import exact.android.images.ImageStore
import java.lang.reflect.Proxy
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.time.Duration
import java.util.concurrent.CountDownLatch
import java.util.concurrent.atomic.AtomicInteger
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotSame
import org.junit.Assert.assertNull
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements
import org.robolectric.annotation.RealObject
import org.robolectric.shadow.api.Shadow
import org.robolectric.shadows.ShadowChoreographer
import org.robolectric.shadows.ShadowInputMethodManager
import org.robolectric.shadows.ShadowViewRootImpl
import org.robolectric.util.ReflectionHelpers
import org.robolectric.util.ReflectionHelpers.ClassParameter

/** Android closes the keyboard only for a window that is still there. */
@Implements(InputMethodManager::class)
class WindowKeyboard : ShadowInputMethodManager() {
    @Implementation override fun hideSoftInputFromWindow(token: IBinder?, flags: Int): Boolean =
        token != null && super.hideSoftInputFromWindow(token, flags)
}

/** A window whose keyboard the test shows, and moves in place of the system. */
@Implements(className = "android.view.ViewRootImpl", isInAndroidSdk = false)
class KeyboardWindow : ShadowViewRootImpl() {
    @RealObject private lateinit var window: Any

    @Implementation fun getWindowInsets(force: Boolean): WindowInsets? = insets ?: Shadow.directlyOn(
        window, "android.view.ViewRootImpl", "getWindowInsets", ClassParameter.from(Boolean::class.javaPrimitiveType, force),
    )

    companion object {
        var insets: WindowInsets? = null

        fun show(keyboard: Int, cutout: Insets = Insets.NONE) = WindowInsets.Builder().apply {
            if (cutout != Insets.NONE) {
                setDisplayCutout(DisplayCutout(cutout, null, Rect(150, 0, 170, cutout.top), null, null))
                if (Build.VERSION.SDK_INT >= 30) setInsets(WindowInsets.Type.displayCutout(), cutout)
            }
            if (Build.VERSION.SDK_INT < 30) {
                @Suppress("DEPRECATION")
                setSystemWindowInsets(Insets.of(0, 24, 0, maxOf(48, keyboard))).setStableInsets(Insets.of(0, 24, 0, 48))
            } else {
                setInsets(WindowInsets.Type.statusBars(), Insets.of(0, 24, 0, 0))
                setInsets(WindowInsets.Type.navigationBars(), Insets.of(0, 0, 0, 48))
                setInsets(WindowInsets.Type.ime(), Insets.of(0, 0, 0, keyboard))
                setVisible(WindowInsets.Type.ime(), keyboard > 0)
            }
        }.build().also { insets = it }
    }
}

/** Hands a request to move the keyboard to the test. */
@Implements(className = "android.view.InsetsController", isInAndroidSdk = false, minSdk = 30)
class KeyboardControl {
    @Implementation fun controlWindowInsetsAnimation(
        types: Int, duration: Long, curve: Interpolator?, cancel: CancellationSignal?, listener: WindowInsetsAnimationControlListener,
    ) = asked(listener)

    companion object {
        var asked: (WindowInsetsAnimationControlListener) -> Unit = {}
    }
}

/** The fields of a dialog mount with the page. Their `autofocus` counts when the dialog opens. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class DialogAutofocusTest {
    private val activity = Robolectric.buildActivity(ExactActivity::class.java).get()
    private var keyboard = false
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val measurer = TextMeasurer(1f)
    private val vectors = ExactVectorRenderer(activity.assets)
    private val theme = ExactThemeState()
    private val page = ExactCanvasView(
        activity, scene, measurer, images, vectors, theme,
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    /** How often the host asked the app to close a dialog. */
    private val closes = AtomicInteger()
    private val typed = mutableListOf<String>()
    private val owner = OwnerGate("DialogAutofocusTest")
    private val dialogs = ExactDialogHost(
        activity, scene, measurer, images, vectors, theme, owner,
        handleProvider = { closes.incrementAndGet(); 0L }, nowMsProvider = { 0L }, onDrainOwner = {}, onPress = { _, _, _ -> },
        onScrollReport = { _, _, _ -> }, onGestureCommit = { _, _, _, _, _, _ -> },
        onCreateSheetFieldHost = { root, canvas, active ->
            ExactFieldHost(
                activity, activity.packageName, root, scene, canvas, isSurfaceActive = active,
                onDispatchText = { id, _, gen, text, _, settled ->
                    typed += text
                    scene.nodes.getValue(id).text = text.uppercase()
                    settled(gen, true, false)
                },
                onDispatchEnd = { _, _, _, _, _, _ -> },
                onDispatchFocus = { _, _, _, _ -> },
            )
        },
        onSheetLocalScroll = {}, hostCanvas = { page },
    )

    private fun node(id: Int, parent: Int, what: Int, dialog: Boolean = false, autofocus: Boolean = false) {
        scene.nodes[id] = SceneNode(id).apply {
            parentId = parent
            kind = what
            generation = 1
            if (dialog) flags = FLAG_DIALOG_ROOT
            if (autofocus) scrollFlags = 16
            y = (id % 10) * 40f
            width = 200f
            height = if (dialog) 200f else 40f
        }
        if (what == KIND_FIELD) scene.editableIds.add(id)
    }

    init {
        node(10, 0, KIND_BOX, dialog = true)
        node(11, 10, KIND_FIELD)
        node(12, 10, KIND_FIELD, autofocus = true)
        node(13, 10, KIND_FIELD, autofocus = true)
        scene.nodes.getValue(10).children = intArrayOf(11, 12, 13)
        dialogs.onActivityActiveChanged(true)
        shadowOf(activity.getSystemService(InputMethodManager::class.java))
            .setSoftInputVisibilityHandler { keyboard = it }
    }

    private fun show(kind: Int, open: Int, dark: Boolean = false, closedby: Int = 2, action: String? = null, detents: String = "", panelDark: Boolean? = null, fullSize: Boolean = false, grabber: Int = GRABBER_AUTO) {
        val tail = ByteBuffer.allocate(128).order(ByteOrder.LITTLE_ENDIAN)
        tail.putInt(ExactDialogHost.DIALOG_TAIL_MAGIC).putInt(1).putInt(10).putInt(1)
        val scheme = when (panelDark) {
            null -> 0
            false -> 1
            true -> 2
        }
        tail.put(kind.toByte()).put(1).put(closedby.toByte()).put(open.toByte())
        val edge = if (fullSize) 16 else 0
        tail.put((edge or (scheme shl 2) or grabber).toByte()).putInt(0)
        tail.put(0) // no backdrop
        for (words in listOf("", detents, "")) tail.putInt(words.length).put(words.toByteArray())
        tail.putInt(if (action == null) 0 else 1)
        if (action != null) tail.putInt(14).putInt(1).put(0).put(1).putInt(action.length).put(action.toByteArray()).putInt(0)
        if (open != 0) tail.putInt(1).putInt(10) else tail.putInt(0)
        tail.flip()
        dialogs.applyTail(tail)
        dialogs.sync(dark, commands = null)
        shadowOf(Looper.getMainLooper()).idle()
        val window = dialogs.topWindow()?.decorView ?: return
        val root = ReflectionHelpers.callInstanceMethod<Any>(View::class.java, window, "getViewRootImpl")
        Shadow.extract<ShadowViewRootImpl>(root).callWindowFocusChanged(true)
        shadowOf(Looper.getMainLooper()).idle()
    }

    private fun focused() = dialogs.topFields()?.focusedField()?.nodeId

    @After fun close() {
        KeyboardControl.asked = {}
        KeyboardWindow.insets = null
        show(1, open = 0)
        images.shutdown()
    }

    @Test fun aSheetStartsInItsFirstAutofocusFieldEachTime() = opens(1)

    @Test fun aPopoverDoesToo() = opens(1, open = 2)

    @Test fun anAlertDoesToo() = opens(0)

    /** Without touch, Android gives the focus to the first field of a new window. */
    @Test fun aBoxThatTakesKeysStartsWithThemBesideAPlainField() {
        scene.nodes.getValue(12).scrollFlags = 0
        scene.editableIds.remove(13)
        node(13, 10, KIND_BOX, autofocus = true)
        scene.nodes.getValue(13).flags = FLAG_FOCUSABLE or (1 shl 14)
        for (touch in listOf(true, false)) {
            InstrumentationRegistry.getInstrumentation().setInTouchMode(touch)
            show(1, open = 1)
            assertEquals("touch: $touch", 13, dialogs.presented.getValue(10).sheetCanvas!!.keysNode(left = false))
            assertNull(focused())
            show(1, open = 0)
        }
    }

    /** One update can bring a box with `autofocus` to the page and to the dialog in front of it. */
    @Test fun aBoxOfThePageLeavesTheKeysToTheDialogInFront() {
        for (id in listOf(12, 13)) scene.nodes.getValue(id).scrollFlags = 0
        page.pairKeys({ !dialogs.hasOpenDialog() }) { _, _, _, send -> send("") }
        show(1, open = 1)
        val sheet = dialogs.presented.getValue(10).sheetCanvas!!
        node(20, 0, KIND_BOX, autofocus = true)
        node(14, 10, KIND_BOX, autofocus = true)
        scene.nodes.getValue(10).children += 14
        scene.roots = intArrayOf(10, 20)
        for (id in listOf(20, 14)) {
            scene.nodes.getValue(id).flags = FLAG_FOCUSABLE or (1 shl 14)
            scene.noteKeys(scene.nodes.getValue(id), null)
        }
        for (canvas in listOf(page, sheet)) canvas.onSceneUpdated()
        shadowOf(Looper.getMainLooper()).idle()
        assertEquals("the page", 0, page.keysNode(left = false))
        assertEquals("the dialog", 14, sheet.keysNode(left = false))
    }

    private fun opens(kind: Int, open: Int = 1) {
        repeat(2) {
            keyboard = false
            show(kind, open)
            assertEquals(12, focused())
            assertTrue("no keyboard", keyboard)
            // An update of the open dialog leaves the focus where the person put it.
            dialogs.topFields()!!.bindings.getValue(11).view.requestFocus()
            show(kind, open)
            assertEquals(11, focused())
            show(kind, open = 0)
        }
    }

    @Test @Config(shadows = [WindowKeyboard::class]) fun theKeyboardClosesWithTheDialog() {
        for (kind in 0..1) {
            show(kind, open = 1)
            assertTrue("no keyboard", keyboard)
            show(kind, open = 0)
            assertFalse("the keyboard stays", keyboard)
        }
        show(0, open = 1, action = "Send")
        // A button takes the focus off the field before the app closes the alert.
        (dialogs.presented.getValue(10).dialog as AlertDialog).getButton(DialogInterface.BUTTON_POSITIVE).performClick()
        show(0, open = 0)
        assertFalse("the keyboard stays", keyboard)
        // The theme builds an open alert again, which keeps its keyboard.
        show(0, open = 1)
        show(0, open = 1, dark = true)
        assertTrue("no keyboard", keyboard)
    }

    @Test fun anAlertThatTheThemeBuildsAgainKeepsItsFocus() {
        show(0, open = 1)
        val first = dialogs.topFields()!!
        first.bindings.getValue(13).view.requestFocus()
        show(0, open = 1, dark = true)
        assertNotSame(first, dialogs.topFields())
        assertEquals(13, focused())
    }

    /** The next scene can open another sheet, whose field then takes the focus. */
    @Test fun aThemeChangeRepaintsASheetAndLeavesItsFieldsToTheNextScene() {
        show(1, open = 1)
        val request = arrayListOf(13)
        scene.autofocusRequests = request
        dialogs.onThemeChanged(true, syncingDialogs = false)
        val sheet = dialogs.presented.getValue(10)
        assertTrue(sheet.sheetCanvas!!.isDarkMode)
        assertEquals(theme.sheetSurfaceArgb(true), (sheet.sheetCard!!.background as GradientDrawable).color!!.defaultColor)
        assertSame(request, scene.autofocusRequests)
        show(1, open = 1, dark = true)
        assertNull(scene.autofocusRequests)
    }

    @Test fun theSheetAndGrabberFollowThePanelScheme() {
        fun checkPanel(dark: Boolean) {
            val sheet = dialogs.presented.getValue(10)
            val card = sheet.sheetCard!!
            val pill = ReflectionHelpers.getField<View>(card, "grabberPill")
            fun colour(view: View) = (view.background as GradientDrawable).color!!.defaultColor
            assertEquals(theme.sheetSurfaceArgb(dark), colour(card))
            assertEquals(grabberPillArgb(theme.onSurfaceArgb(dark)), colour(pill))
            assertEquals(dark, sheet.sheetCanvas!!.isDarkMode)
        }
        show(1, open = 1, panelDark = true)
        checkPanel(true)
        dialogs.onThemeChanged(true, syncingDialogs = false)
        checkPanel(true)
        dialogs.onThemeChanged(false, syncingDialogs = false)
        checkPanel(true)
        show(1, open = 1, dark = true, panelDark = false)
        checkPanel(false)
        show(1, open = 1, dark = true)
        checkPanel(true)
        dialogs.onThemeChanged(false, syncingDialogs = false)
        checkPanel(false)
    }

    /** Its buttons are Android's own, so no canvas hears the press. */
    @Test fun aButtonOfAnAlertEndsTheCompositionFirst() {
        val node = scene.nodes.getValue(12)
        node.flags = FLAG_EDITABLE or FLAG_FIELD_POLICY or FLAG_FIELD_INPUT or FLAG_FIELD_COMPUTED
        show(0, open = 1, action = "Send")
        val edit = dialogs.topFields()!!.bindings.getValue(12).view
        val keyboard = edit.onCreateInputConnection(EditorInfo())!!
        keyboard.setComposingText("yes", 1)
        show(0, open = 1, action = "Send")
        assertEquals("yes", edit.text.toString())
        val before = closes.get()
        val alert = dialogs.presented.getValue(10).dialog as AlertDialog
        alert.getButton(DialogInterface.BUTTON_POSITIVE).performClick()
        assertEquals("YES", edit.text.toString())
        assertEquals(listOf("yes"), typed)
        CountDownLatch(1).run { owner.post(::countDown); await() }
        assertEquals(1, closes.get() - before)
    }

    @Test fun accessibilityServicesReachTheFieldOfAnAlertWhileItIsInFront() {
        show(0, open = 1)
        val field = dialogs.topFields()!!.bindings.getValue(12).view
        assertTrue(field.createAccessibilityNodeInfo().isEditable)
        dialogs.onActivityActiveChanged(false)
        assertFalse(field.createAccessibilityNodeInfo().isEditable)
        dialogs.onActivityActiveChanged(true)
        assertTrue(field.createAccessibilityNodeInfo().isEditable)
    }

    /** TalkBack passes a text by if a layout around it says that it takes a press. */
    @Test fun aPressBesideASheetClosesItAndNoLayoutAroundItIsAButton() {
        for (closedby in listOf(2, 1)) {
            show(1, open = 1, closedby = closedby)
            val field = dialogs.topFields()!!.bindings.getValue(12).view
            val around = generateSequence(field.parent) { it.parent }.filterIsInstance<View>().toList()
            for (layout in around) layout.createAccessibilityNodeInfo().let {
                assertFalse("$layout", it.isClickable || it.isFocusable)
            }
            val before = closes.get()
            for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
                val touch = MotionEvent.obtain(0, 0, action, 1f, 1f, 0)
                around.last().dispatchTouchEvent(touch)
                touch.recycle()
            }
            CountDownLatch(1).run { owner.post(::countDown); await() }
            assertEquals(if (closedby == 2) 1 else 0, closes.get() - before)
            show(1, open = 0)
        }
    }

    /** The card, the keyboard and the rows of a list in it move with one finger, and nothing jumps at the ends. */
    @Test @Config(sdk = [36], shadows = [KeyboardWindow::class, KeyboardControl::class])
    fun aSheetFollowsTheFingerThatMovesItsKeyboard() = follows(1)

    /** This one keeps its top and grows. */
    @Test @Config(sdk = [36], shadows = [KeyboardWindow::class, KeyboardControl::class])
    fun aSheetOfFullHeightDoesToo() = follows(1, detents = "large")

    /** It moves half as far as the keyboard, and its rows scroll by the other half. */
    @Test @Config(sdk = [36], shadows = [KeyboardWindow::class, KeyboardControl::class])
    fun aCentredDialogDoesToo() = follows(3)

    /** The open keyboard leaves this one less than its height, so it grows before it moves. */
    @Test @Config(sdk = [36], shadows = [KeyboardWindow::class, KeyboardControl::class])
    fun aTallCentredDialogDoesToo() = follows(3, high = 300)

    /** A dialog with a list under a finger, and a system whose keyboard is 200 pixels high. */
    private inner class Drag(private val kind: Int, detents: String, private val high: Int) {
        val list = SceneNode(14).apply {
            parentId = 10
            kind = KIND_SCROLL
            flags = FLAG_SCROLLS or FLAG_KEYBOARD_FOLLOWS
            width = 200f
            height = high.toFloat()
            contentHeight = 1000f
            scrollY = 500f
        }
        private val sheet: ExactDialogHost.PresentedDialog
        val backdrop: KeyboardBackdrop
        val edge: Int
        val moves = mutableListOf<Int>()
        private var now = 0L

        init {
            scene.editableIds.clear()
            scene.nodes.getValue(10).run {
                height = high.toFloat()
                children = intArrayOf(14)
            }
            scene.nodes[14] = list
            show(kind, open = 1, detents = detents)
            sheet = dialogs.presented.getValue(10)
            backdrop = sheet.sheetBackdrop as KeyboardBackdrop
            edge = backdrop.height
            KeyboardControl.asked = ::ready
        }

        private val keyboard = Proxy.newProxyInstance(
            javaClass.classLoader, arrayOf(WindowInsetsAnimationController::class.java),
        ) { _, call, values ->
            when (call.name) {
                "getShownStateInsets" -> Insets.of(0, 0, 0, 200)
                "getHiddenStateInsets" -> Insets.NONE
                "setInsetsAndAlpha" -> { moves += (values[0] as Insets).bottom; null }
                else -> null
            }
        } as WindowInsetsAnimationController

        fun ready(listener: WindowInsetsAnimationControlListener) {
            // The system lays the window out for the end of the way that the keyboard can go.
            report(0)
            listener.onReady(keyboard, WindowInsets.Type.ime())
        }

        fun report(keyboard: Int) {
            backdrop.dispatchApplyWindowInsets(KeyboardWindow.show(keyboard))
            idle(0)
        }

        fun idle(ms: Long) = shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(ms))

        fun touch(action: Int, y: Int, after: Long = 20) {
            now += after
            val event = MotionEvent.obtain(0, now, action, 160f, y.toFloat(), 0)
            dialogs.topWindow()!!.superDispatchTouchEvent(event)
            event.recycle()
            idle(0)
        }

        /** The card's content ends where a keyboard of this height, or the bar, puts it. The card itself extends behind the bar. */
        fun assertRests(what: String, keyboard: Int) {
            val inset = keyboard.coerceIn(48, 200)
            val space = edge - 24 - inset
            val below = if (kind == 3) (space - minOf(high, space)) / 2 else 0
            assertEquals(what, inset + below, edge - sheet.sheetCard!!.run { bottom - paddingBottom })
        }

        fun rows() = IntArray(2).also(sheet.sheetCanvas!!::getLocationInWindow)[1] - list.scrollY
    }

    private fun follows(kind: Int, detents: String = "", high: Int = 200) = Drag(kind, detents, high).run {
        for ((lift, end) in listOf(edge - 180 to 200, edge - 60 to 48)) {
            report(200)
            list.scrollY = 500f
            moves.clear()
            assertRests("before", 200)
            touch(MotionEvent.ACTION_DOWN, edge - 340)
            touch(MotionEvent.ACTION_MOVE, edge - 300)
            assertRests("above the keyboard", 200)
            val held = rows() - (edge - 300)
            for (y in listOf(edge - 220, edge - 150, edge - 90, edge - 120, edge - 20, lift)) {
                touch(MotionEvent.ACTION_MOVE, y)
                assertRests("the card at $y", edge - y)
                assertEquals("the rows at $y", held, rows() - y, 1f)
                if (y != edge - 220) assertEquals("the keyboard at $y", (edge - y).coerceAtMost(200), moves.last())
            }
            // It rests before it leaves, so the keyboard goes to the nearer end.
            touch(MotionEvent.ACTION_MOVE, lift, after = 320)
            touch(MotionEvent.ACTION_UP, lift)
            idle(300)
            assertRests("after the finger left at $lift", end)
            report(if (end == 200) 200 else 0)
            idle(1000)
            assertRests("once the system agrees", end)
        }
        // The person taps the field again.
        report(200)
        assertRests("open again", 200)
    }

    /** The system can take a moment to hand the keyboard over. */
    @Test @Config(sdk = [36], shadows = [KeyboardWindow::class, KeyboardControl::class])
    fun aSecondDragTakesTheKeyboardThatTheFirstStillWaitsFor() = Drag(1, "", 200).run {
        for (late in listOf(false, true)) {
            var waits: WindowInsetsAnimationControlListener? = null
            KeyboardControl.asked = { listener ->
                // A new request ends the one before it.
                waits?.onCancelled(null)
                if (waits == null) waits = listener else ready(listener)
            }
            report(200)
            list.scrollY = 500f
            touch(MotionEvent.ACTION_DOWN, edge - 340)
            touch(MotionEvent.ACTION_MOVE, edge - 300)
            touch(MotionEvent.ACTION_MOVE, edge - 190)
            touch(MotionEvent.ACTION_MOVE, edge - 190, after = 320)
            touch(MotionEvent.ACTION_UP, edge - 190)
            assertRests("while it waits", 200)
            list.scrollY = 500f
            touch(MotionEvent.ACTION_DOWN, edge - 340, after = 400)
            touch(MotionEvent.ACTION_MOVE, edge - 300)
            val held = rows() - (edge - 300)
            if (late) {
                val first = waits!!
                waits = null
                ready(first)
                idle(300)
                // The first drag ended near the top, so the keyboard returns.
                report(200)
                KeyboardControl.asked = ::ready
                assertRests("after the late answer", 200)
            }
            for (y in listOf(edge - 220, edge - 150, edge - 90, edge - 60)) {
                touch(MotionEvent.ACTION_MOVE, y)
                assertRests("the card at $y", edge - y)
                assertEquals("the rows at $y", held, rows() - y, 1f)
            }
            touch(MotionEvent.ACTION_MOVE, edge - 60, after = 320)
            touch(MotionEvent.ACTION_UP, edge - 60)
            idle(300)
            report(0)
            idle(1000)
            assertRests("at the end", 0)
        }
    }

    @Test @Config(sdk = [36], shadows = [KeyboardWindow::class, KeyboardControl::class])
    fun aCardThatLandedIsNotLaidOutAgain() = Drag(1, "", 200).run {
        report(200)
        touch(MotionEvent.ACTION_DOWN, edge - 340)
        touch(MotionEvent.ACTION_MOVE, edge - 300)
        touch(MotionEvent.ACTION_MOVE, edge - 150)
        touch(MotionEvent.ACTION_MOVE, edge - 150, after = 320)
        touch(MotionEvent.ACTION_UP, edge - 150)
        idle(300)
        report(200)
        var passes = 0
        backdrop.getChildAt(0).setOnApplyWindowInsetsListener { _, insets -> insets.also { passes++ } }
        idle(1000)
        assertEquals(0, passes)
    }

    /** The next touch can land on a card that still moves to its end. */
    @Test @Config(sdk = [36], shadows = [KeyboardWindow::class, KeyboardControl::class])
    fun aDragFromACardOnItsWayMovesTheKeyboardWithTheFinger() = Drag(1, "", 200).run {
        report(200)
        touch(MotionEvent.ACTION_DOWN, edge - 340)
        touch(MotionEvent.ACTION_MOVE, edge - 300)
        touch(MotionEvent.ACTION_MOVE, edge - 110)
        touch(MotionEvent.ACTION_MOVE, edge - 110, after = 320)
        // Show one frame at a time.
        ShadowChoreographer.setPaused(true)
        ShadowChoreographer.setFrameDelay(Duration.ofMillis(16))
        touch(MotionEvent.ACTION_UP, edge - 110)
        idle(20)
        touch(MotionEvent.ACTION_DOWN, edge - 300)
        val under = rows()
        repeat(3) { idle(20) }
        assertTrue("the card moved under the finger", rows() < under - 50)
        touch(MotionEvent.ACTION_MOVE, edge - 260)
        ShadowChoreographer.setPaused(false)
        idle(100)
        report(200)
        for (y in listOf(edge - 190, edge - 150, edge - 90)) {
            touch(MotionEvent.ACTION_MOVE, y)
            assertEquals("the keyboard at $y", edge - y, moves.last())
            assertRests("the card at $y", edge - y)
        }
    }

    /** Where the card and its page start, the radius of the upper corners, and whether the dialog and its canvas ask for light status icons. */
    private fun edge(): List<Any?> = dialogs.presented.getValue(10).run {
        val card = sheetCard!!
        val canvas = sheetCanvas!!
        sheetBackdrop!!.layout(0, 0, sheetBackdrop.width, sheetBackdrop.height)
        val page = card.top + card.content.top
        val radii = (card.background as GradientDrawable).cornerRadii!!
        listOf(card.top, page, radii[0], radii[3], lastBars!!.lightStatusIcons, scene.sheets[canvas] ?: canvas.isDarkMode)
    }

    private fun lowerTo(top: Int) {
        val card = dialogs.presented.getValue(10).sheetCard!!
        card.animateToHeightPx(card.detentHeightPx() + card.top - top)
        shadowOf(Looper.getMainLooper()).idleFor(Duration.ofSeconds(1))
    }

    /** Open a sheet in dark mode, as wide as the window unless [width] is set. */
    private fun openEdge(
        fullSize: Boolean, detents: String = "large", radius: Float = 0f, width: Float = 0f, color: Long = 0xFFFFFFFF,
        panelDark: Boolean? = null, insets: WindowInsets = KeyboardWindow.show(0), grabber: Int = GRABBER_AUTO,
    ) {
        scene.nodes.getValue(10).run {
            this.width = width
            bgColor = color.toInt()
            radiusTL = radius
            radiusTR = radius
        }
        show(1, open = 1, dark = true, detents = detents, panelDark = panelDark, fullSize = fullSize, grabber = grabber)
        dialogs.presented.getValue(10).sheetBackdrop!!.dispatchApplyWindowInsets(insets)
        shadowOf(Looper.getMainLooper()).idle()
    }

    /** The status bar of this window is 24 pixels high. */
    @Test @Config(shadows = [KeyboardWindow::class]) fun aFullSizeSheetStartsAtTheTopOfTheScreen() {
        openEdge(fullSize = false)
        assertEquals(listOf(24, 24, 20f, 20f, true, true), edge())
        val page = dialogs.presented.getValue(10).sheetCanvas!!.height
        openEdge(fullSize = true)
        assertEquals("at the tallest stop", listOf(0, 24, 0f, 0f, false, false), edge())
        assertEquals("the page keeps its height", page, dialogs.presented.getValue(10).sheetCanvas!!.height)
        lowerTo(8)
        assertEquals("on the way down", listOf(8, 24, 8f, 8f, false, false), edge())
        lowerTo(16)
        assertEquals("behind less than half of the status bar", listOf(16, 24, 16f, 16f, true, true), edge())
        lowerTo(100)
        assertEquals("lower", listOf(100, 100, 20f, 20f, true, true), edge())
        openEdge(fullSize = true, radius = 12f)
        assertEquals("with a radius of its own", listOf(0, 24, 12f, 12f, false, false), edge())
        // The keyboard shortens the page and leaves the top where it is.
        dialogs.presented.getValue(10).sheetBackdrop!!.dispatchApplyWindowInsets(KeyboardWindow.show(200))
        shadowOf(Looper.getMainLooper()).idle()
        assertEquals("over the keyboard", listOf(0, 24, 12f, 12f, false, false), edge())
        assertEquals(page - 152, dialogs.presented.getValue(10).sheetCanvas!!.height)
        show(1, open = 0)
        val stops = listOf(false, true).map { full ->
            openEdge(full, detents = "medium large")
            edge().also { show(1, open = 0) }
        }
        assertEquals("a lower stop", stops[0], stops[1])
    }

    @GraphicsMode(GraphicsMode.Mode.NATIVE)
    @Test @Config(shadows = [KeyboardWindow::class]) fun statusIconsSuitOnlyWhatIsBehindThem() {
        fun light() = edge().takeLast(2)
        openEdge(fullSize = true, width = 200f)
        assertEquals("beside a narrow sheet", listOf(true, true), light())
        openEdge(fullSize = true, color = 0xCCFFFFFF)
        assertEquals("over a translucent white sheet", listOf(false, false), light())
        val card = dialogs.presented.getValue(10).sheetCard!!
        val picture = Bitmap.createBitmap(card.width, card.height, Bitmap.Config.ARGB_8888)
        card.draw(Canvas(picture))
        assertEquals("the page's colour behind the status bar", 0xCC, picture.getPixel(160, 12) ushr 24)
        openEdge(fullSize = true, color = 0x33FFFFFF)
        assertEquals("over a sheet that shows the page behind it", listOf(true, true), light())
        openEdge(fullSize = true, panelDark = false)
        assertEquals("a light sheet at the top", listOf(false, false), light())
        lowerTo(100)
        assertEquals("the dark page above a light sheet", listOf(true, true), light())
    }

    @Test @Config(shadows = [KeyboardWindow::class]) fun aFullSizeSheetGoesOnBehindACutout() {
        fun mode() = dialogs.topWindow()!!.attributes.layoutInDisplayCutoutMode
        openEdge(fullSize = false)
        assertEquals(LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT, mode())
        openEdge(fullSize = true, insets = KeyboardWindow.show(0, Insets.of(0, 40, 0, 0)), grabber = GRABBER_VISIBLE)
        val fill = if (Build.VERSION.SDK_INT < 30) LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES else LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
        assertEquals(fill, mode())
        val card = dialogs.presented.getValue(10).sheetCard!!
        assertEquals("a cutout taller than the status bar", listOf(0, 40, 0f, 0f, false, false), edge())
        assertEquals("the handle starts below the cutout", 40, card.getChildAt(1).top)
        val width = card.width
        for (side in listOf(Insets.of(40, 0, 0, 0), Insets.of(0, 0, 40, 0))) {
            openEdge(fullSize = true, insets = KeyboardWindow.show(0, side))
            edge()
            assertEquals("beside $side", listOf(side.left, width - side.right), listOf(card.left, card.right))
        }
        openEdge(fullSize = false)
        assertEquals("the page takes the attribute back", LAYOUT_IN_DISPLAY_CUTOUT_MODE_DEFAULT, mode())
    }

    /** An opaque gradient hides the translucent colour under it. */
    @GraphicsMode(GraphicsMode.Mode.NATIVE)
    @Test @Config(shadows = [KeyboardWindow::class]) fun aGradientGoesOnOverThePagesColour() {
        val tail = ByteBuffer.allocate(50).putInt(0x45584752).put(0).putInt(0).putInt(1).putInt(10)
        for (value in listOf(0f, 0f, 0f, 1f)) tail.putFloat(value)
        tail.put(2).putFloat(0f).putInt(Color.WHITE).putFloat(1f).putInt(Color.WHITE).rewind()
        scene.gradients.applyTail(tail, scene, whole = false)
        scene.nodes.getValue(10).run {
            this.width = 320f
            height = 400f
        }
        openEdge(fullSize = true, width = 320f, color = 0xCC000000)
        val card = dialogs.presented.getValue(10).sheetCard!!
        edge()
        val picture = Bitmap.createBitmap(card.width, card.height, Bitmap.Config.ARGB_8888)
        card.draw(Canvas(picture))
        assertEquals("behind the status bar", Color.WHITE, picture.getPixel(160, 12))
    }

    /** Android 11 forgets the icons of a window whose attributes change. */
    @Test @Config(sdk = [30], shadows = [KeyboardWindow::class]) fun theCutoutKeepsTheIconsOnAndroid11() {
        fun icons() = dialogs.topWindow()!!.insetsController!!.systemBarsAppearance
        val dark = APPEARANCE_LIGHT_STATUS_BARS or APPEARANCE_LIGHT_NAVIGATION_BARS
        openEdge(fullSize = true)
        dialogs.topWindow()!!.insetsController!!.setSystemBarsAppearance(dark, dark)
        dialogs.topWindow()!!.fillCutout(false)
        assertEquals(dark, icons())
    }

    @Test @Config(shadows = [KeyboardWindow::class]) fun aFullSizeSheetMovesByItsTop() {
        openEdge(fullSize = true, grabber = GRABBER_VISIBLE)
        var now = 0L
        fun touch(action: Int, y: Float) {
            now += 200
            val event = MotionEvent.obtain(0, now, action, 160f, y, 0)
            dialogs.topWindow()!!.superDispatchTouchEvent(event)
            event.recycle()
            shadowOf(Looper.getMainLooper()).idle()
        }
        // 30 pixels below the status bar, where a sheet without the attribute can be dragged too.
        touch(MotionEvent.ACTION_DOWN, 54f)
        touch(MotionEvent.ACTION_MOVE, 94f)
        assertEquals("under the finger", 40, edge().first())
        touch(MotionEvent.ACTION_UP, 94f)
        shadowOf(Looper.getMainLooper()).idleFor(Duration.ofSeconds(1))
        assertEquals("a short drag returns", 0, edge().first())
    }

    @Test fun aFieldThatTakesNoTextIsPassedBy() {
        for (what in listOf(FLAG_DISABLED, FLAG_FIELD_READONLY)) {
            scene.nodes.getValue(12).flags = what
            show(1, open = 1)
            assertEquals(13, focused())
            show(1, open = 0)
        }
    }
}
