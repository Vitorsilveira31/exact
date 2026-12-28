@file:Suppress("DEPRECATION", "UNCHECKED_CAST")
package exact.android

import android.app.Activity
import android.graphics.Color
import android.graphics.Insets
import android.graphics.Rect
import android.os.Looper
import android.view.View
import android.view.ViewGroup
import android.view.WindowInsets
import android.widget.FrameLayout
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

private const val STATUS = View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR
private const val NAVIGATION = View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR

/** Android 10 draws the page behind its bars, as later versions do. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29], manifest = Config.NONE, qualifiers = "w400dp-h800dp-mdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class WindowEdgesTest {
    private val controller = Robolectric.buildActivity(Activity::class.java)
    private val activity = controller.get().apply { setTheme(android.R.style.Theme_DeviceDefault_Light_NoActionBar) }
    private val decor: View
        get() = activity.window.decorView
    private val page = FrameLayout(activity)

    init { controller.setup() }

    /** Show the content behind the bars. The view root collects the flags in its next traversal. */
    private fun show(content: View) {
        activity.setContentView(content)
        activity.window.applyEdgeToEdge(Color.WHITE)
        shadowOf(Looper.getMainLooper()).idle()
    }

    /** Report insets as the window manager does, through the view root. */
    private fun deliver(bottom: Int, width: Int = 400, height: Int = 800) {
        val info = View::class.java.getDeclaredField("mAttachInfo").apply { isAccessible = true }.get(decor)!!
        for ((name, edge) in listOf("mContentInsets" to bottom, "mStableInsets" to 48)) {
            (info.javaClass.getDeclaredField(name).apply { isAccessible = true }.get(info) as Rect).set(0, 24, 0, edge)
        }
        val root = decor.parent
        root.javaClass.getDeclaredMethod("dispatchApplyInsets", View::class.java).apply { isAccessible = true }.invoke(root, decor)
        fun fixed(n: Int) = View.MeasureSpec.makeMeasureSpec(n, View.MeasureSpec.EXACTLY)
        decor.measure(fixed(width), fixed(height))
        decor.layout(0, 0, width, height)
    }

    @Test fun thePageFillsTheWindowAndKnowsTheBarsFromTheKeyboard() {
        show(page)
        val insets = ExactWindowInsets(activity, 1f) {}
        insets.attach(page)
        for ((bottom, safe, keyboard) in listOf(Triple(48, 48f, 0f), Triple(300, 48f, 300f), Triple(48, 48f, 0f), Triple(0, 0f, 0f))) {
            deliver(bottom)
            assertEquals(800, page.height)
            val font = insets.current.font
            assertEquals(WindowSample(400f, 800f, font, 24f, 0f, safe, 0f, keyboard), insets.current)
        }
        // The page can hear of the keyboard before the root holds the new insets.
        page.dispatchApplyWindowInsets(WindowInsets.Builder().setSystemWindowInsets(Insets.of(0, 24, 0, 300)).build())
        assertEquals(300f, insets.current.keyboard, 0f)
        // A tab bar of 80 around the page covers the buttons and part of the keyboard.
        activity.setContentView(object : FrameLayout(activity) {
            override fun dispatchApplyWindowInsets(insets: WindowInsets): WindowInsets {
                getChildAt(0).dispatchApplyWindowInsets(insets.inset(0, 0, 0, 80))
                return insets
            }
        }.apply {
            (page.parent as ViewGroup).removeView(page)
            addView(page)
        })
        for ((bottom, keyboard) in listOf(48 to 0f, 300 to 220f)) {
            deliver(bottom)
            assertEquals(0f, insets.current.bottom, 0f)
            assertEquals(keyboard, insets.current.keyboard, 0f)
        }
    }

    @Test fun thePageHearsOfNoSizeUntilASmallWindowHasGrownBack() {
        show(page)
        val heard = mutableListOf<WindowSample>()
        val insets = measureWindow(activity, 1f) { heard += it }
        insets.attach(page)
        deliver(48)
        heard.clear()
        fun shrinkAndLeave() {
            insets.hold(page, true)
            page.visibility = View.GONE
            deliver(0, 160, 90)
            // Android can say that the small window is gone before the window has its next size.
            page.visibility = View.VISIBLE
            insets.hold(page, false)
            deliver(0, 160, 90)
            assertEquals(emptyList<WindowSample>(), heard)
        }
        shrinkAndLeave()
        repeat(2) { deliver(48) }
        assertEquals(emptyList<WindowSample>(), heard)
        // The keyboard shows that the page listens again.
        deliver(300)
        assertEquals(300f, heard.single().keyboard, 0f)
        deliver(48)
        heard.clear()
        shrinkAndLeave()
        // The person turned the device in the meantime.
        activity.resources.configuration.apply {
            screenWidthDp = 800
            screenHeightDp = 400
        }
        repeat(2) { deliver(48, 800, 400) }
        assertEquals(listOf(WindowSample(800f, 400f, insets.current.font, 24f, 0f, 48f, 0f, 0f)), heard)
    }

    @Test fun thePageChoosesTheStatusIconsAndTheThemeTheButtons() {
        val scene = SceneState()
        val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
        val canvas = ExactCanvasView(
            activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
            { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
        )
        val header = SceneNode(1).apply { width = 400f; height = 80f }
        scene.nodes[1] = header
        scene.roots = intArrayOf(1)
        show(canvas)
        deliver(48)
        fun icons() = decor.systemUiVisibility and (STATUS or NAVIGATION)
        fun icons(dark: Boolean): Int {
            canvas.isDarkMode = dark
            activity.window.applySystemBarAppearance(dark)
            scene.applyStatus(canvas, canvas.primitives)
            return icons()
        }
        assertEquals(STATUS or NAVIGATION, icons(dark = false))
        assertEquals(0, icons(dark = true))
        // The header asks for light icons on a light page, and for dark icons on a dark one.
        scene.readStatus(header, ByteBuffer.wrap(byteArrayOf(0x41)))
        assertEquals(NAVIGATION, icons(dark = false))
        // A theme change leaves them to the page.
        activity.window.applySystemBarAppearance(dark = false)
        assertEquals(NAVIGATION, icons())
        scene.readStatus(header, ByteBuffer.wrap(byteArrayOf(0x40)))
        assertEquals(STATUS, icons(dark = true))
        // While it fades in or out, it has them from halfway.
        val fade = GestureController.TransformState()
        val gestures = canvas.gestures
        val styles = GestureController::class.java.getDeclaredField("styles").apply { isAccessible = true }.get(gestures)
            as MutableMap<Int, GestureController.StyleSlot>
        val motion = CanvasMotion(0, 0, 0, 0f, 0f, 1f, null)
        for ((ends, drawn, wins) in listOf(
            Triple(0f to 1f, 0f, false), Triple(0f to 1f, 0.4f, false), Triple(0f to 1f, 0.6f, true), Triple(0f to 1f, Float.NaN, true),
            Triple(1f to 0f, 1f, true), Triple(1f to 0f, 0.6f, true), Triple(1f to 0f, 0.4f, false), Triple(1f to 0f, Float.NaN, false),
            Triple(0f to 0.4f, 0.1f, false), Triple(0f to 0.4f, 0.3f, true), Triple(0f to 0.4f, Float.NaN, true),
            Triple(0.6f to 0f, 0.2f, false),
            Triple(0.4f to 0f, 0.3f, true), Triple(0.4f to 0f, 0.1f, false),
            // A header that is seen at both ends keeps them.
            Triple(0.4f to 1f, 0.4f, true), Triple(1f to 0.4f, 0.5f, true),
        )) {
            val (from, to) = ends
            styles[header.id] = GestureController.StyleSlot(0, motion, to, fade, from)
            header.opacity = to
            fade.opacityOverride = drawn
            assertEquals("from $from to $to, drawn at $drawn", if (wins) STATUS else 0, icons(dark = true))
        }
        header.opacity = 1f
        styles[header.id] = GestureController.StyleSlot(0, motion, 1f, fade, Float.NaN)
        fade.opacityOverride = 0.2f
        assertEquals("keyframe", 0, icons(dark = true))
        fade.opacityOverride = Float.NaN
        fade.opacity = 0.2f
        assertEquals("gesture", 0, icons(dark = true))
        fade.opacity = 0.6f
        assertEquals(STATUS, icons(dark = true))
        // Below the bar it has no say.
        header.y = 100f
        assertEquals(0, icons(dark = true))
    }

    @Config(application = ExactApplication::class)
    @Test fun aModeThatChangesInAPauseWaitsForItsScene() {
        val app = Robolectric.buildActivity(ExactActivity::class.java)
        val shown = app.get().apply { setTheme(android.R.style.Theme_DeviceDefault_Light_NoActionBar) }
        // This window has no native engine. Keep the owner from opening a plan or loading JNI.
        shown.owner.close {}
        app.create().start().resume()
        assertEquals(false, shown.canvasView.isDarkMode)
        app.pause()
        // The resources change, and nothing calls onConfigurationChanged.
        RuntimeEnvironment.setQualifiers("+night")
        assertEquals(false, shown.canvasView.isDarkMode)
        app.resume()
        shown.canvasView.primitives.themeState.sampleScheme(true, false) { error("Resume missed night mode") }
        // No scene has the new mode's colours yet.
        assertEquals(false, shown.canvasView.isDarkMode)
        app.pause().stop().destroy()
    }

    @Test fun aNewModeComesOnceWithTheNextWholeScene() {
        val theme = ExactThemeState()
        theme.startScheme(false)
        theme.sampleScheme(false, false) { error("Every resume would wake the session") }
        var sampled = false
        theme.sampleScheme(true, false) { sampled = it }
        assertTrue(theme.requestScheme(sampled))
        // An app that reads the scheme hands it to the session as it takes the next frame.
        theme.drainScheme({ true }) {}
        assertEquals(null, theme.takeScheme(false))
        assertEquals(true, theme.takeScheme(true))
        assertEquals(null, theme.takeScheme(true))
    }
}
