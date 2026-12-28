package exact.android

import android.app.Activity
import android.graphics.Color
import android.os.SystemClock
import android.text.Spanned
import android.text.TextPaint
import android.text.style.CharacterStyle
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.ListView
import android.widget.TextView
import exact.android.images.ImageStore
import java.time.Duration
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

/** The rows of an open select, as the platform draws them. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36, 37], manifest = Config.NONE, qualifiers = "w400dp-h800dp-mdpi")
class SelectMenuLookTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val picked = mutableListOf<String>()

    init {
        scene.nodes[1] = SceneNode(1).apply {
            kind = KIND_BUTTON
            flags = FLAG_PRESSABLE
            y = 100f
            width = 200f
            height = 48f
            label = "Size"
        }
        scene.roots = intArrayOf(1)
        activity.setContentView(canvas)
        controller.windowFocusChanged(true)
        shadowOf(activity.mainLooper).idle()
    }

    @After fun close() {
        scene.dismissMenu()
        images.shutdown()
        controller.pause().stop().destroy()
    }

    private fun open(dark: Boolean, vararg options: Choice): ListView {
        scene.selects[1] = Choices(options.toList(), 0)
        picked.clear()
        assertTrue(scene.showMenu(activity, 1, 0, dark, canvas, picked::add))
        shadowOf(activity.mainLooper).idle()
        return checkNotNull(find(shadowOf(activity.application).latestPopupWindow.contentView))
    }

    private inline fun <reified T : View> find(root: View, accepts: (T) -> Boolean = { true }): T? {
        val left = ArrayDeque(listOf(root))
        while (left.isNotEmpty()) {
            val view = left.removeFirst()
            if (view is T && accepts(view)) return view
            if (view is ViewGroup) for (i in 0 until view.childCount) left.add(view.getChildAt(i))
        }
        return null
    }

    /** The radio button of a row is a text view too. */
    private fun title(row: View) = checkNotNull(find<TextView>(row) { it.text.isNotEmpty() })

    private fun check(dark: Boolean, line: String) {
        val list = open(dark, Choice(1, "Small$line", "s", true), Choice(2, "Large$line", "l", false))
        val (usual, dim) = List(2) { inkOf(title(list.getChildAt(it))) }
        assertEquals("one ink for the lines of a disabled option", 1, dim.size)
        assertTrue("$usual and $dim", usual.all { Color.alpha(dim.single()) < 0.6f * Color.alpha(it) })
        val row = list.getChildAt(1)
        assertFalse(row.isEnabled)
        val info = AccessibilityNodeInfo.obtain()
        row.onInitializeAccessibilityNodeInfo(info)
        assertFalse(info.isEnabled)
        assertEquals("Large" + line.replace("\t", ""), "${title(row).text}")
        tap(list, 1)
        assertEquals(emptyList<String>(), picked)
        tap(list, 0)
        assertEquals(1, picked.size)
    }

    /** The colours that the letters of [title] are drawn in. */
    private fun inkOf(title: TextView): Set<Int> {
        val text = title.text as? Spanned ?: return setOf(title.currentTextColor)
        return text.indices.filter { !text[it].isWhitespace() }.map { at ->
            TextPaint(title.paint).run {
                color = title.currentTextColor
                drawableState = title.drawableState
                text.getSpans(at, at + 1, CharacterStyle::class.java).forEach { it.updateDrawState(this) }
                color
            }
        }.toSet()
    }

    private fun tap(list: ListView, index: Int) {
        val row = list.getChildAt(index)
        val x = row.left + row.width / 2f
        val y = row.top + row.height / 2f
        val at = SystemClock.uptimeMillis()
        for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP)) {
            list.dispatchTouchEvent(MotionEvent.obtain(at, SystemClock.uptimeMillis(), action, x, y, 0))
            shadowOf(activity.mainLooper).idleFor(Duration.ofMillis(200))
        }
    }

    @Test fun aDisabledOptionLooksDisabledAndTakesNoTap() {
        for (dark in listOf(false, true)) for (line in listOf("", "\t\nTwice as wide")) check(dark, line)
    }

    @Test fun aRowThatIsUsedAgainForAnEnabledOptionLosesTheLook() {
        val line = "\t\nmore"
        val list = open(false, Choice(1, "Small$line", "s", true), Choice(2, "Large$line", "l", false))
        val row = list.getChildAt(1)
        list.adapter.getView(0, row, list)
        assertEquals(inkOf(title(list.getChildAt(0))), inkOf(title(row)))
    }
}
