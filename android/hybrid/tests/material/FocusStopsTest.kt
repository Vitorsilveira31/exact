package exact.android

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.os.Looper
import android.view.KeyEvent
import android.view.KeyEvent.*
import android.view.MotionEvent
import android.view.View
import exact.android.images.ImageStore
import java.nio.ByteBuffer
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

private const val KEYS = FLAG_FOCUSABLE or (1 shl 14)
private const val PASSED_BY = 1 shl 16

private const val FIRST = 2
private const val SAVE = 3
private const val VOLUME = 4
private const val DELETE = 5
private const val BOX = 6
private const val PASSED = 7
private const val OFF = 8
private const val DRAWING = 9
private const val LAST = 10

/** A page with every kind of element that a keyboard reaches, one below the other. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE, qualifiers = "mdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class FocusStopsTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val heard = mutableListOf<String>()
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, id, _ -> heard += "press $id" }, { _, _ -> },
        { _, id, _, _, value -> heard += "$id ${value.substringBefore('\n')}" }, {},
    )
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas, onDispatchText = { _, _, _, _, _, _ -> },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )
    private val image = Bitmap.createBitmap(400, 400, Bitmap.Config.ARGB_8888)
    private val stops = listOf(FIRST, SAVE, VOLUME, DELETE, BOX, DRAWING, LAST)

    init {
        node(1).apply { y = 0f; height = 400f; children = (FIRST..LAST).toList().toIntArray() }
        for (id in listOf(FIRST, LAST)) node(id, KIND_FIELD).also { scene.editableIds.add(id) }
        for (id in listOf(SAVE, DELETE)) node(id, KIND_PRESSABLE, FLAG_PRESSABLE).apply { role = ROLE_BUTTON; bgColor = Color.CYAN }
        val slider = node(VOLUME, KIND_RANGE)
        scene.readSlider(slider, ByteBuffer.allocate(17).putFloat(5f).putFloat(0f).putFloat(10f).putFloat(1f).put(0).apply { flip() })
        for (id in listOf(BOX, DRAWING)) node(id, flags = KEYS)
        node(PASSED, flags = KEYS or PASSED_BY)
        node(OFF, flags = KEYS or FLAG_DISABLED)
        scene.roots = intArrayOf(1)
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        fields.sync(darkMode = false)
        val size = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        page.measure(size, size)
        page.layout(0, 0, 400, 400)
        update()
    }

    @After fun finish() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    private fun node(id: Int, kind: Int = KIND_BOX, flags: Int = 0) = SceneNode(id).also {
        it.parentId = if (id == 1) 0 else 1
        it.kind = kind
        it.flags = flags
        it.y = (id - FIRST) * 40f
        it.width = 400f
        it.height = 32f
        scene.nodes[id] = it
    }

    /** Give the canvas the scene and draw it. */
    private fun update() {
        scene.revision++
        scene.axTopologyChanged = true
        canvas.onSceneUpdated()
        image.eraseColor(Color.TRANSPARENT)
        canvas.draw(Canvas(image))
        shadowOf(Looper.getMainLooper()).idle()
    }

    /** The element that has the focus. */
    private fun focused(): Int? = when (val view = page.findFocus()) {
        is ExactFieldHost.ExactEditText -> view.binding?.id
        canvas -> canvas.stops.current()?.tag as Int?
        else -> view?.tag as Int?
    }

    /** What the window does with Tab, once no view has used it. */
    private fun move(direction: Int): Int? {
        assertTrue("$direction from ${focused()}", page.findFocus().focusSearch(direction).requestFocus(direction))
        return focused()
    }

    /** The window and then its views hear a key. */
    private fun press(key: Int) {
        for (event in listOf(ACTION_DOWN, ACTION_UP).map { KeyEvent(it, key) }) {
            scene.releaseKey(event)
            page.dispatchKeyEvent(event)
        }
        shadowOf(Looper.getMainLooper()).idle()
    }

    /** The elements with a ring. */
    private fun rings(): List<Int> {
        update()
        return (FIRST..LAST).filter { image.getPixel(200, (it - FIRST) * 40 + 2) == Color.BLACK }
    }

    @Test fun tabStopsOnceAtEachElementInBothDirections() {
        fields.bindings.getValue(FIRST).view.requestFocusFromTouch()
        assertEquals(stops.drop(1) + FIRST, stops.map { move(View.FOCUS_FORWARD) })
        assertEquals(stops.reversed(), stops.map { move(View.FOCUS_BACKWARD) })
        scene.nodes.getValue(VOLUME).flags = FLAG_DISABLED
        scene.nodes.getValue(BOX).flags = KEYS or FLAG_AX_HIDDEN
        update()
        assertEquals(listOf(SAVE, DELETE, DRAWING, LAST), List(4) { move(View.FOCUS_FORWARD) })
    }

    @Test fun oneElementHasTheRingAndTheKeys() {
        fields.bindings.getValue(FIRST).view.requestFocusFromTouch()
        for (id in stops.drop(1)) {
            assertEquals(id, move(View.FOCUS_FORWARD))
            heard.clear()
            press(KEYCODE_DPAD_UP)
            when (id) {
                VOLUME -> assertEquals(listOf("4 6.0", "4 6.0"), heard)
                BOX, DRAWING -> assertEquals(listOf("$id ArrowUp", "$id ArrowUp"), heard)
                else -> assertEquals(emptyList<String>(), heard)
            }
            if (id in listOf(VOLUME, BOX, DRAWING)) assertEquals(listOf(id), rings())
            else assertEquals("$id has the platform's own look", emptyList<Int>(), rings())
        }
    }

    @Test fun aTouchTakesTheRingAndTabGoesOnFromThere() {
        assertTrue(canvas.requestFocus())
        canvas.focusKeys(BOX)
        assertEquals("focus() shows no ring", emptyList<Int>(), rings())
        assertEquals(DRAWING, move(View.FOCUS_FORWARD))
        assertEquals(listOf(DRAWING), rings())
        val down = MotionEvent.obtain(1, 1, MotionEvent.ACTION_DOWN, 200f, 170f, 0)
        canvas.dispatchTouchEvent(down)
        down.recycle()
        assertEquals(emptyList<Int>(), rings())
        canvas.focusKeys(PASSED)
        assertEquals("the place of an element that Tab passes by", DRAWING, move(View.FOCUS_FORWARD))
        assertEquals(BOX, move(View.FOCUS_BACKWARD))
        scene.nodes.getValue(BOX).flags = KEYS or FLAG_DISABLED
        update()
        assertEquals("a disabled element keeps no focus", null, focused())
    }

    @Test fun aStopOutOfSightScrollsIntoView() {
        val list = scene.nodes.getValue(1)
        list.kind = KIND_SCROLL
        list.flags = FLAG_SCROLLS
        list.height = 160f
        list.contentHeight = 400f
        update()
        assertTrue(canvas.requestFocus())
        canvas.focusKeys(BOX)
        assertEquals(DRAWING, move(View.FOCUS_FORWARD))
        assertTrue("${list.scrollY}", list.scrollY >= 280f + 32f - 160f)
    }

    @Test fun nextOnATouchScreenGoesToTheNextField() {
        fields.bindings.getValue(FIRST).view.requestFocus()
        val views = ArrayList<View>()
        page.addFocusables(views, View.FOCUS_FORWARD, View.FOCUSABLES_TOUCH_MODE)
        assertEquals(listOf(FIRST, LAST), views.map { (it as ExactFieldHost.ExactEditText).binding?.id })
        assertFalse(canvas in views)
    }
}
