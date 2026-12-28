package exact.android

import android.app.Activity
import android.appwidget.AppWidgetManager
import android.content.ComponentName
import android.content.Intent
import android.content.IntentFilter
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.os.Bundle
import android.os.Looper
import android.os.SystemClock
import android.util.SizeF
import android.view.View
import android.view.ViewGroup
import android.widget.Chronometer
import android.widget.FrameLayout
import android.widget.ImageView
import android.widget.TextView
import exact.android.images.ImageStore
import kotlin.math.abs
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

private const val INSET = 16

/** What the views of a widget show, against the canvas of an app with the same component. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [31, 35], qualifiers = "mdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class WidgetPaintTest {
    private class Frame(val width: Int, val height: Int, val fields: List<String>, val scenes: List<ByteArray>)

    private val activity by lazy { Robolectric.buildActivity(Activity::class.java).setup().get() }

    private fun frames() = activity.assets.open("widget-paint.txt").bufferedReader().readLines().chunked(4).map { (size, fields, light, dark) ->
        val (width, height) = size.split(' ').map(String::toInt)
        fun bytes(hex: String) = hex.chunked(2).map { it.toInt(16).toByte() }.toByteArray()
        Frame(width, height, fields.split('|'), listOf(bytes(light), bytes(dark)))
    }

    /** The views of a widget whose frame has [fields], in a place of its size. */
    private fun widget(width: Int, height: Int, fields: List<String>): View {
        val name = ComponentName(activity, Activity::class.java)
        shadowOf(activity.packageManager).run {
            addActivityIfNotPresent(name)
            addIntentFilterForActivity(name, IntentFilter(Intent.ACTION_MAIN).apply { addCategory(Intent.CATEGORY_LAUNCHER) })
        }
        widgetFile(activity, "a.values").run { parentFile!!.mkdirs(); writeText("0 []\n") }
        val manager = AppWidgetManager.getInstance(activity)
        val id = shadowOf(manager).createWidget(TestWidget::class.java, activity.resources.getIdentifier("exact_widget_name", "layout", activity.packageName))
        val size = SizeF((width + 2 * INSET).toFloat(), (height + 2 * INSET).toFloat())
        manager.updateAppWidgetOptions(id, Bundle().apply {
            putParcelableArrayList(AppWidgetManager.OPTION_APPWIDGET_SIZES, arrayListOf(size))
        })
        WidgetViews(activity, "a", "61", name) { _, _, _, _, _, _ -> fields.toTypedArray() }.show(manager, intArrayOf(id))
        val view = shadowOf(manager).getViewFor(id)
        return place(view, size.width.toInt(), size.height.toInt())
    }

    private fun place(view: View, width: Int, height: Int): View {
        (view.parent as? ViewGroup)?.removeView(view)
        val page = FrameLayout(activity)
        page.addView(view)
        activity.setContentView(page)
        fun exactly(size: Int) = View.MeasureSpec.makeMeasureSpec(size, View.MeasureSpec.EXACTLY)
        page.measure(exactly(width), exactly(height))
        page.layout(0, 0, width, height)
        return page
    }

    private fun pixels(view: View): Bitmap = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888).also { view.draw(Canvas(it)) }

    private fun app(frame: Frame, dark: Boolean): Bitmap {
        val scene = SceneState()
        scene.applyDelta(frame.scenes[if (dark) 1 else 0])
        val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
        val canvas = ExactCanvasView(
            activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
            { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
        )
        canvas.isDarkMode = dark
        val page = place(canvas, frame.width, frame.height)
        pixels(page)
        // The app decodes its pictures on another thread.
        val end = System.nanoTime() + 5_000_000_000
        val shown = scene.nodes.values.filter { it.imageUrl.startsWith("assets/") }
        while (shown.any { images.getOrFetch(it.imageUrl, it.width.toInt(), it.height.toInt(), it.objectFit) == null }) {
            check(System.nanoTime() < end) { "the app shows no picture" }
            shadowOf(Looper.getMainLooper()).idle()
            Thread.sleep(5)
        }
        scene.nodes.values.forEach { it.renderDirty = true }
        return pixels(page).also { images.shutdown() }
    }

    private fun compare(dark: Boolean) {
        val frames = frames()
        assertEquals(2, frames.size)
        for (frame in frames) {
            val expected = app(frame, dark)
            val shown = pixels(widget(frame.width, frame.height, frame.fields))
            // Both hosts can leave the same empty space for a symbol with no Android artwork.
            val symbol = frame.fields.chunked(WidgetItem.FIELDS).map(::WidgetItem).single { it.symbol }
            val ink = if (dark) Color.CYAN else Color.RED
            assertTrue("the symbol has its own ink", (0 until symbol.height.toInt()).any { y ->
                (0 until symbol.width.toInt()).any { x ->
                    shown.getPixel(INSET + symbol.x.toInt() + x, INSET + symbol.y.toInt() + y) == ink
                }
            })
            val away = (0 until frame.width * frame.height).map { at ->
                val (x, y) = at % frame.width to at / frame.width
                val (a, b) = expected.getPixel(x, y) to shown.getPixel(x + INSET, y + INSET)
                listOf(24, 16, 8, 0).maxOf { abs((a ushr it and 255) - (b ushr it and 255)) }
            }
            // The canvas of the app starts a box between two pixels, which moves the smooth edge of a curve a little.
            val (most, edges) = away.max() to away.count { it > 3 }
            assertTrue("${frame.width} by ${frame.height}, dark $dark: $edges pixels differ, by up to $most", most <= 12 && edges <= 4)
            assertTrue((0 until frame.width).map { expected.getPixel(it, 20) }.distinct().size > 20)
        }
    }

    @Test fun aWidgetShowsThePixelsOfTheAppInTheLight() = compare(false)

    @Test @Config(qualifiers = "night-mdpi") fun aWidgetShowsThePixelsOfTheAppInTheDark() = compare(true)

    /** One item of a frame. [changed] names fields by their place in `WidgetItem`. */
    private fun item(x: Int, y: Int, width: Int, height: Int, vararg changed: Pair<Int, Any>): List<String> {
        val fields = MutableList(WidgetItem.FIELDS) { "" }
        val plain = mapOf(
            0 to x, 1 to y, 2 to width, 3 to height, 4 to 0, 5 to 0, 6 to 0, 7 to 0, 11 to 0, 12 to "0 0 0 0 0 0 0 0",
            25 to "0 0 0 0", 26 to "0 0 0 0 0 0 0 0", 27 to 0, 31 to 1, 32 to 1,
        )
        for ((at, value) in plain + changed) fields[at] = "$value"
        return fields
    }

    private fun countdown(x: Int, y: Int) = item(
        x, y, 60, 20, 13 to "countdown", 14 to "1:30", 15 to System.currentTimeMillis() + 90_500.0, 16 to 14, 17 to 400,
        18 to 0, 19 to 0, 20 to "${Color.BLACK} ${Color.WHITE}", 21 to 0, 22 to 0, 23 to 0, 24 to 1,
    )

    private fun <T : View> View.all(type: Class<T>): List<T> = when {
        type.isInstance(this) -> listOf(type.cast(this)!!)
        this is ViewGroup -> (0 until childCount).flatMap { getChildAt(it).all(type) }
        else -> emptyList()
    }

    @Test fun aWidgetMeasuresAndShowsSeparateLettersWithTabularFigures() {
        val label = item(
            0, 0, 100, 24, 13 to "text", 14 to "office", 15 to 0, 16 to 16, 17 to 400,
            18 to 0, 19 to 2, 20 to "${Color.BLACK} ${Color.WHITE}", 21 to 0, 22 to 0, 23 to 0.25f, 24 to 1,
        )
        val measured = WidgetText(activity.resources.displayMetrics).paint(16f, 400, 0, 2, 0.25f)
        val shown = widget(100, 40, label).all(TextView::class.java).single { it.text.toString() == "office" }
        for (paint in listOf(measured, shown.paint)) {
            assertEquals(6, paint.officeAdvances())
            assertTrue(paint.fontFeatureSettings.orEmpty().contains("tnum"))
        }
    }

    /** A flattened widget would show the time of its last update for ever. */
    @Test fun aPictureAboveACountdownLeavesItRunning() {
        val fog = item(0, 0, 100, 40, 10 to "assets/fog.png")
        val page = widget(100, 40, item(0, 0, 100, 40, 4 to Color.WHITE, 5 to Color.WHITE, 32 to 3) + countdown(0, 0) + fog)
        val clock = page.all(Chronometer::class.java).single()
        assertTrue(clock.isCountDown && clock.base > SystemClock.elapsedRealtime() + 80_000)
        val before = clock.text.toString()
        val shown = pixels(page)
        SystemClock.setCurrentTimeMillis(SystemClock.uptimeMillis() + 30_000)
        clock.base = clock.base
        assertNotEquals(before, clock.text.toString())
        assertTrue(!shown.sameAs(pixels(page)))
        val pictures = page.all(ImageView::class.java).filter { it.width == 100 }
        assertTrue("the picture is above the time", pictures.any { it.drawable != null })
    }

    @Test fun aFadedBoxFadesATimeInItOnce() {
        fun page(opacity: Double) = widget(
            100, 40,
            item(0, 0, 100, 40, 4 to Color.WHITE, 5 to Color.WHITE, 32 to 3) +
                item(0, 0, 100, 40, 4 to Color.RED, 5 to Color.RED, 31 to opacity, 32 to 2) + countdown(4, 4),
        )
        // Android smooths a text in a layer without colour, so both have one. Both show the same second.
        val (full, half) = listOf(0.999, 0.5).map { opacity ->
            val shown = page(opacity)
            shown.all(Chronometer::class.java).single().base = SystemClock.elapsedRealtime() + 90_500
            pixels(shown)
        }
        var ink = 0
        for (y in INSET until INSET + 40) for (x in INSET until INSET + 100) {
            val (a, b) = full.getPixel(x, y) to half.getPixel(x, y)
            if (Color.red(a) < 60) ink++
            // Half of the group is over white, whatever lies on what inside it. Android gives ink in a layer a little
            // more contrast; ink that faded twice would be 40 levels away.
            for (channel in listOf(Color::red, Color::green, Color::blue)) assertEquals((channel(a) + 255) / 2f, channel(b).toFloat(), 12f)
        }
        assertTrue("the time has ink", ink > 5)
    }

    @Test fun theOuterBoxFadesWithItsBackground() {
        val gradient = frames().first().fields.chunked(WidgetItem.FIELDS).first { it[28].isNotEmpty() }[28]
        for (fill in listOf("", gradient)) {
            val outer = item(0, 0, 100, 40, 4 to Color.RED, 5 to Color.RED, 28 to fill, 29 to fill, 31 to 0.5, 32 to 2)
            val child = item(0, 0, 40, 40, 4 to Color.BLUE, 5 to Color.BLUE)
            val shown = pixels(widget(100, 40, outer + child))
            val over = shown.getPixel(INSET + 10, INSET + 10)
            assertEquals(128f, Color.alpha(over).toFloat(), 1f)
            assertEquals(0, Color.red(over))
            assertEquals(255, Color.blue(over))
            assertEquals(128f, Color.alpha(shown.getPixel(2, 20)).toFloat(), 1f)
        }
    }

    @Test fun aLargePictureIsSampledThenAveraged() {
        val painter = WidgetPainter(activity)
        val picture = Painting(WidgetItem(item(0, 0, 32, 32, 10 to "assets/stripes.png")), 32, 32)
        // At mdpi the 512 by 512 picture fits the decode budget at half size.
        assertEquals(4L * (256 * 256 + 32 * 32), painter.bytes(listOf(picture), 1f))
        painter.paint(listOf(picture))
        // One white column in eight becomes one in four after sampling, then grey after averaging.
        assertEquals(64f, Color.red(picture.light.getPixel(16, 16)).toFloat(), 1f)
    }

    @Test fun thePicturesOfAnUpdateShareOneBudget() {
        // The screen of mdpi has 320 by 470 pixels, and an update may hold one and a half of it.
        val metrics = activity.resources.displayMetrics
        val room = 6L * metrics.widthPixels * metrics.heightPixels
        fun painting(width: Int, height: Int, vararg changed: Pair<Int, Any>) = Painting(WidgetItem(item(0, 0, width, height, *changed)), width, height)
        val picture = 10 to "assets/fog.png"
        val painter = WidgetPainter(activity)
        // The picture itself has 32 by 32 pixels, which are in memory while its box is painted.
        val single = painter.bytes(listOf(painting(32, 32, picture)), 1f)
        assertTrue("$single", single >= 4L * (32 * 32 + 32 * 32))
        val plain = painter.bytes(listOf(painting(32, 32, 33 to 1)), 1f)
        assertEquals(4L * 32 * 32, plain)
        assertEquals("light and dark", 2 * plain, painter.bytes(listOf(painting(32, 32, 33 to 1, 30 to "1 2")), 1f))

        val many = List(12) { painting(metrics.widthPixels, metrics.heightPixels / 2, 30 to "${Color.RED} ${Color.BLUE}", 33 to 500_000) } +
            painting(metrics.widthPixels, metrics.heightPixels, picture)
        painter.paint(many)
        val bitmaps = many.flatMap { listOf(it.light, it.dark) }.distinct()
        assertEquals("one bitmap for a picture without a tint", 25, bitmaps.size)
        val held = bitmaps.sumOf { it.allocationByteCount.toLong() }
        assertTrue("$held of $room", held <= room && held > room / 2)
        assertTrue(bitmaps.all { it.width > 1 && it.height > 1 })
    }

    /** The background of the outer box reaches the edge of the widget, and its border does not. */
    @Test fun theGradientOfTheOuterBoxFillsTheWidget() {
        val frame = frames().first()
        // The second box of the shared component has a gradient from red to blue.
        val gradient = frame.fields.chunked(WidgetItem.FIELDS).first { it[28].isNotEmpty() }[28]
        val ink = List(8) { Color.BLACK }.joinToString(" ")
        val shown = pixels(widget(100, 40, item(0, 0, 100, 40, 25 to "2 2 2 2", 26 to ink, 28 to gradient, 29 to gradient)))
        val (left, right) = shown.getPixel(1, 30) to shown.getPixel(shown.width - 2, 30)
        assertTrue(Color.red(left) > 240 && Color.blue(left) < 15 && Color.blue(right) > 240 && Color.red(right) < 15)
        assertEquals(Color.BLACK, shown.getPixel(INSET + 1, 30))
        assertNotEquals(Color.BLACK, shown.getPixel(INSET - 1, 30))
    }
}

class TestWidget : ExactWidget("a", "61")
