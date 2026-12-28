package exact.android

import android.app.Activity
import android.os.SystemClock
import android.text.Spanned
import android.text.style.LocaleSpan
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.view.ViewConfiguration
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.TextView
import exact.android.images.ImageStore
import exact.android.power.WindowRequestActivity
import java.time.Duration
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers
import org.robolectric.util.ReflectionHelpers.ClassParameter

private const val HIDDEN_AFTER_LIFT = 1500L

/** The tooltip window that Android opens for [words], if it is on the screen. */
internal fun tooltip(words: String): WindowManager.LayoutParams? {
    val global = Class.forName("android.view.WindowManagerGlobal")
    val windows = ReflectionHelpers.callStaticMethod<Any>(global, "getInstance")
    return ReflectionHelpers.getField<List<View>>(windows, "mViews")
        .filter { root -> ArrayList<View>().also { root.findViewsWithText(it, words, View.FIND_VIEWS_WITH_TEXT) }.any { it is TextView } }
        .map { it.layoutParams as WindowManager.LayoutParams }
        .find { it.type != WindowManager.LayoutParams.TYPE_BASE_APPLICATION }
}

/** Android's own tooltips over the canvas. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE, qualifiers = "w400dp-h800dp-mdpi")
class HintTest {
    private val controller = Robolectric.buildActivity(WindowRequestActivity::class.java)
        .also { it.get().setTheme(android.R.style.Theme_DeviceDefault_NoActionBar) }.setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val pressed = ArrayList<Int>()
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, id, _, _, _ -> pressed += id }, {},
    )
    private val top get() = IntArray(2).also(canvas::getLocationInWindow)[1]

    init {
        scene.roots = intArrayOf(1)
        node(1, 0, KIND_SCROLL, 0f, 700f) { flags = FLAG_SCROLLS; contentHeight = 2000f }
        for ((id, y) in listOf(DRAFT to 200f, REPORT to 400f)) {
            node(id, 1, KIND_BUTTON, y, 40f) {
                x = 100f
                width = 80f
                flags = FLAG_PRESSABLE
                label = "Icon"
                hintId = id + 1
            }
            node(id + 1, 1, KIND_TEXT, 0f, 0f) { text = "Save" }
        }
        activity.setContentView(FrameLayout(activity).apply { addView(canvas) })
        controller.windowFocusChanged(true)
        update()
    }

    @After fun finish() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    private fun node(id: Int, parent: Int, kind: Int, top: Float, tall: Float, change: SceneNode.() -> Unit = {}) =
        SceneNode(id).apply {
            parentId = parent
            this.kind = kind
            width = 400f
            height = tall
            y = top
            change()
            scene.nodes[id] = this
            scene.nodes[parent]?.let { it.children += id }
        }

    private fun update() {
        scene.revision++
        canvas.onSceneUpdated()
        rest(0)
    }

    private fun rest(ms: Long) = shadowOf(activity.mainLooper).idleFor(Duration.ofMillis(ms))
    private fun long() = ViewConfiguration.getLongPressTimeout() + 50L

    private var began = 0L
    private fun event(action: Int, y: Float, source: Int, buttons: Int = 0, x: Float = 110f): MotionEvent {
        val now = SystemClock.uptimeMillis()
        if (action == MotionEvent.ACTION_DOWN) began = now
        val pointer = arrayOf(MotionEvent.PointerProperties().apply {
            toolType = if (source == InputDevice.SOURCE_MOUSE) MotionEvent.TOOL_TYPE_MOUSE else MotionEvent.TOOL_TYPE_FINGER
        })
        val place = arrayOf(MotionEvent.PointerCoords().apply { this.x = x; this.y = y; pressure = 1f; size = 1f })
        return MotionEvent.obtain(began, now, action, 1, pointer, place, 0, buttons, 1f, 1f, 0, 0, source, 0)
    }

    private fun touch(action: Int, y: Float, source: Int = InputDevice.SOURCE_TOUCHSCREEN, buttons: Int = 0) {
        canvas.dispatchTouchEvent(event(action, y, source, buttons))
    }

    /**
     * What the window does with each event of a pointer above the screen. It is a pen, because a mouse
     * event of this simulation has no cursor position, by which Android 16 finds the view.
     */
    private fun hover(y: Float, x: Float = 110f, action: Int = MotionEvent.ACTION_HOVER_MOVE) {
        val decor = activity.window.decorView
        val event = event(action, y + top, InputDevice.SOURCE_STYLUS, x = x)
        decor.dispatchGenericMotionEvent(event)
        ReflectionHelpers.callInstanceMethod<Boolean>(
            View::class.java, decor, "dispatchTooltipHoverEvent", ClassParameter.from(MotionEvent::class.java, event),
        )
    }

    private fun hold(y: Float) {
        touch(MotionEvent.ACTION_DOWN, y)
        rest(long())
    }

    private fun shown(): WindowManager.LayoutParams? {
        rest(0)
        return tooltip("Save")
    }

    @Test fun aHeldTooltipIsBesideItsButtonAndOutlastsTheFinger() {
        val children = canvas.childCount
        hold(420f)
        // It is above the finger, and in the middle of the narrow button.
        val at = checkNotNull(shown())
        assertTrue("${at.y}", at.y - top in 300..400)
        assertTrue("${at.x}", at.x in -61..-59)
        touch(MotionEvent.ACTION_UP, 420f)
        rest(HIDDEN_AFTER_LIFT - 100)
        assertTrue(shown() != null)
        rest(200)
        assertNull(shown())
        assertEquals(children, canvas.childCount)
        assertNull(canvas.hintAnchor)
        assertEquals(emptyList<Int>(), pressed)
        touch(MotionEvent.ACTION_DOWN, 420f)
        rest(50)
        touch(MotionEvent.ACTION_UP, 420f)
        rest(long())
        assertNull(shown())
        assertEquals(listOf(REPORT), pressed)
    }

    @Test fun aTooltipOverAPrivatePageIsPrivate() {
        fun secure() = checkNotNull(shown()).flags and WindowManager.LayoutParams.FLAG_SECURE != 0
        for (private in listOf(0, 1)) {
            activity.applyCapture(private)
            hold(420f)
            assertEquals(private == 1, secure())
            touch(MotionEvent.ACTION_UP, 420f)
            rest(HIDDEN_AFTER_LIFT + 100)
            hover(220f)
            rest(1000)
            assertEquals(private == 1, secure())
            hover(420f, x = 300f)
            rest(1000)
        }
    }

    @Test fun aHoverCanFollowALongPressOnTheSameButton() {
        hold(220f)
        touch(MotionEvent.ACTION_UP, 220f)
        hover(220f)
        rest(HIDDEN_AFTER_LIFT + 100)
        assertEquals(240, checkNotNull(shown()).y - top)
    }

    @Test fun theLastTooltipDoesNotHideTheNextOne() {
        hold(220f)
        touch(MotionEvent.ACTION_UP, 220f)
        rest(900)
        hold(420f)
        rest(1000)
        assertTrue(shown() != null)
    }

    @Test fun aHoverMovesTheTooltipBetweenButtonsWithTheSameWords() {
        for ((y, below) in listOf(220f to 240, 420f to 440)) {
            hover(y)
            assertNull(shown())
            rest(1000)
            assertEquals(below, checkNotNull(shown()).y - top)
        }
        hover(420f, x = 300f)
        assertNull(shown())
        rest(1000)
        assertNull(shown())
        hover(220f)
        rest(1000)
        hover(220f, action = MotionEvent.ACTION_HOVER_EXIT)
        assertNull(shown())
    }

    @Test fun onlyAFingerOrTheFirstButtonHolds() {
        for ((button, shows) in listOf(
            MotionEvent.BUTTON_PRIMARY to true, MotionEvent.BUTTON_SECONDARY to false, MotionEvent.BUTTON_STYLUS_PRIMARY to false,
        )) {
            touch(MotionEvent.ACTION_DOWN, 220f, InputDevice.SOURCE_MOUSE, button)
            rest(long())
            assertEquals("$button", shows, shown() != null)
            touch(MotionEvent.ACTION_CANCEL, 220f, InputDevice.SOURCE_MOUSE)
            assertNull(shown())
        }
    }

    @Test fun aHoldEndsWithTheTouchThePageOrTheWindow() {
        val ends = listOf<Pair<String, () -> Unit>>(
            "a move" to { touch(MotionEvent.ACTION_MOVE, 260f) },
            "a second finger" to { touch(MotionEvent.ACTION_POINTER_DOWN or (1 shl MotionEvent.ACTION_POINTER_INDEX_SHIFT), 220f) },
            "a cancel" to { touch(MotionEvent.ACTION_CANCEL, 220f) },
            "a move out and back in one batch" to {
                // The button itself takes no press.
                val batch = event(MotionEvent.ACTION_MOVE, 260f, InputDevice.SOURCE_TOUCHSCREEN)
                batch.addBatch(SystemClock.uptimeMillis(), 110f, 220f, 1f, 1f, 0)
                canvas.dispatchTouchEvent(batch)
            },
            "a dialog" to { canvas.onSurfaceActivityChanged(false) },
            "a hidden window" to { canvas.dispatchWindowVisibilityChanged(View.GONE) },
            "a scroll" to {
                scene.nodes.getValue(1).scrollY = 40f
                canvas.scrolledLocally(scene.nodes.getValue(1))
            },
            "a button that leaves" to {
                scene.nodes.getValue(1).children = intArrayOf(DRAFT + 1, REPORT, REPORT + 1)
                scene.nodes.remove(DRAFT)
                update()
            },
        )
        scene.nodes.getValue(DRAFT).flags = 0
        for (open in listOf(true, false)) for ((name, end) in ends) {
            val draft = scene.nodes.getValue(DRAFT)
            if (open) hold(220f) else touch(MotionEvent.ACTION_DOWN, 220f)
            assertEquals(name, open, shown() != null)
            end()
            assertNull(name, shown())
            rest(long())
            assertNull("$name, later", shown())
            touch(MotionEvent.ACTION_CANCEL, 220f)
            scene.nodes[DRAFT] = draft
            scene.nodes.getValue(1).run { scrollY = 0f; children = intArrayOf(DRAFT, DRAFT + 1, REPORT, REPORT + 1) }
            canvas.dispatchWindowVisibilityChanged(View.VISIBLE)
            update()
        }
    }

    @Test fun anOpenTooltipStaysThroughASmallMoveAndEndsWithItsWords() {
        hold(220f)
        scene.nodes.getValue(DRAFT).y = 202f
        update()
        assertTrue(shown() != null)
        scene.nodes.getValue(DRAFT + 1).text = "Save as"
        update()
        assertNull(shown())
    }

    @Test fun theBoxIsWhatTheScrollerShowsOfTheButton() {
        scene.nodes.getValue(1).scrollY = 220f
        scene.nodes.getValue(DRAFT).width = 320f
        update()
        hover(10f)
        val box = canvas.getChildAt(canvas.childCount - 1)
        assertEquals(listOf(100, 0, 400, 20), listOf(box.left, box.top, box.right, box.bottom))
        assertEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO, box.importantForAccessibility)
        hover(10f, x = 20f)
        assertTrue(canvas.getChildAt(canvas.childCount - 1) !== box)
    }

    @Test fun aHintJoinsTheRunsOfAParagraphAndSeparatesElements() {
        scene.nodes.getValue(DRAFT + 1).run { kind = KIND_BOX; text = "" }
        node(30, DRAFT + 1, KIND_TEXT, 0f, 0f)
        node(31, 30, KIND_TEXT, 0f, 0f) { text = "Save " }
        node(32, 30, KIND_TEXT, 0f, 0f) { text = "all" }
        node(33, DRAFT + 1, KIND_TEXT, 0f, 0f) { text = "Twice" }
        node(34, DRAFT + 1, KIND_BOX, 0f, 0f) { flags = FLAG_COVERED }
        node(35, 34, KIND_TEXT, 0f, 0f) { text = "Hidden" }
        node(36, 30, KIND_TEXT, 0f, 0f) { text = "Invisible"; opacity = 0f }
        assertEquals("Save all Twice", scene.hint(scene.nodes.getValue(DRAFT)))
    }

    @Test fun aScreenReaderGetsOneText() {
        fun read(id: Int) = checkNotNull(canvas.accessibilityNodeProvider.createAccessibilityNodeInfo(id))
        hover(220f)
        assertNull(read(View.NO_ID).tooltipText)
        scene.nodes.getValue(DRAFT + 1).language = "fr"
        val hint = read(DRAFT).tooltipText as Spanned
        assertEquals("Save", hint.toString())
        assertEquals("fr", hint.getSpans(0, hint.length, LocaleSpan::class.java).single().locale?.language)
        scene.nodes.getValue(DRAFT).description = "Save the draft"
        assertEquals("Save the draft", read(DRAFT).tooltipText.toString())
        assertEquals("Icon", read(DRAFT).contentDescription.toString())
    }

    private companion object {
        const val DRAFT = 10
        const val REPORT = 20
    }
}
