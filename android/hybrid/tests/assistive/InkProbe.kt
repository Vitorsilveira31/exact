package exact.android

import android.app.Activity
import android.app.Instrumentation
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Rect
import android.view.PixelCopy
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import kotlin.math.ceil
import kotlin.math.roundToInt

private const val ROW = 72f

// Bits of `SceneNode.textFlags`.
private const val ITALIC = 2
private const val HAS_COLOR = 16
private const val NOWRAP = 64

/** The ink of an italic letter reaches past its advance, which is what its box and the box around it measure. */
internal fun Instrumentation.checkInk(activity: Activity) {
    val whole = listOf("a label", "a nowrap label", "a faded label")
    val names = whole + listOf("a label that hides its overflow", "a line wider than its box")
    val density = activity.resources.displayMetrics.density
    val measurer = TextMeasurer(density)
    val scene = SceneState()
    val image = Bitmap.createBitmap(
        (120 * density).toInt(), (ROW * names.size * density).toInt(), Bitmap.Config.ARGB_8888,
    )
    val captured = CountDownLatch(1)
    var boxRight = 0
    var inkRight = 0
    runOnMainSync {
        fun label(id: Int) = SceneNode(id).apply {
            parentId = id - 1
            kind = KIND_TEXT
            text = "f"
            fontSize = 48f
            textFlags = ITALIC or HAS_COLOR
            textColor = Color.BLACK
            height = 60f
        }
        val paint = measurer.drawPaintFor(label(0), Color.BLACK)
        val advance = ceil(paint.measureText("f")) / density
        boxRight = ((20f + advance) * density).toInt()
        val free = Bitmap.createBitmap(image.width, (ROW * density).toInt(), Bitmap.Config.ARGB_8888)
        Canvas(free).drawText("f", 20f * density, 56f * density, paint)
        inkRight = (0 until free.width).last { x -> (0 until free.height).any { Color.alpha(free.getPixel(x, it)) > 128 } }
        check(inkRight > boxRight) { "The font's f ends at $inkRight, inside its box, which ends at $boxRight" }

        // The direct children of a scroller are recorded one by one.
        scene.roots = intArrayOf(1)
        scene.nodes[1] = SceneNode(1).apply {
            flags = FLAG_SCROLLS
            width = 120f
            height = ROW * names.size
            contentHeight = height
            children = IntArray(names.size) { 10 * (it + 1) }
        }
        for (row in names.indices) {
            val box = SceneNode(10 * (row + 1)).apply {
                parentId = 1
                x = 20f
                y = ROW * row
                width = advance
                height = 60f
                children = intArrayOf(id + 1)
                if (row == 2) opacity = 0.9f
            }
            scene.nodes[box.id] = box
            scene.nodes[box.id + 1] = label(box.id + 1).apply {
                width = advance
                if (row > 0) textFlags = textFlags or NOWRAP
                clipEnabled = row == 3
                if (row == 4) text = "ff"
            }
        }
        val view = ExactCanvasView(
            activity, scene, measurer,
            ImageStore(activity, activity.assets, HttpTransport({ error("no requests") }, false), { it }, {}),
            ExactVectorRenderer(activity.assets), ExactThemeState(),
            onPress = { _, _, _ -> }, onScrollReport = { _, _ -> },
            onGestureCommit = { _, _, _, _, _ -> }, onLocalScroll = {},
        )
        view.setBackgroundColor(Color.WHITE)
        activity.setContentView(view)
        view.viewTreeObserver.registerFrameCommitCallback {
            val origin = IntArray(2)
            view.getLocationInWindow(origin)
            val crop = Rect(0, 0, image.width, image.height).apply { offset(origin[0], origin[1]) }
            PixelCopy.request(activity.window, crop, image, { status ->
                check(status == PixelCopy.SUCCESS) { "Ink capture failed with $status" }
                captured.countDown()
            }, view.handler)
        }
    }
    check(captured.await(5, TimeUnit.SECONDS)) { "Missing ink frame" }
    for ((row, name) in names.withIndex()) {
        val top = (ROW * row * density).toInt()
        val last = (0 until image.width).lastOrNull { x ->
            (top until top + (ROW * density).toInt()).any { Color.red(image.getPixel(x, it)) < 128 }
        }
        check(last != null && if (row < whole.size) last >= inkRight - 1 else last <= boxRight) {
            "The ink of $name ends at $last. The letter ends at $inkRight and its box at $boxRight"
        }
    }
}

internal fun checkGlyphShadow(activity: Activity) {
    val density = activity.resources.displayMetrics.density
    fun px(dp: Int) = (dp * density).roundToInt()
    val scene = SceneState()
    val view = ExactCanvasView(
        activity, scene, TextMeasurer(density),
        ImageStore(activity, activity.assets, HttpTransport({ error("no requests") }, false), { it }, {}),
        ExactVectorRenderer(activity.assets), ExactThemeState(),
        onPress = { _, _, _ -> }, onScrollReport = { _, _ -> },
        onGestureCommit = { _, _, _, _, _ -> }, onLocalScroll = {},
    )
    activity.setContentView(view)
    val pixels = Bitmap.createBitmap(px(96), px(64), Bitmap.Config.ARGB_8888)
    view.layout(0, 0, pixels.width, pixels.height)
    val label = SceneNode(100).apply {
        kind = KIND_TEXT
        text = "78"
        fontSize = 26f
        width = 40f
        height = 40f
        textFlags = HAS_COLOR
        textColor = Color.BLACK
    }
    scene.nodes[label.id] = label
    scene.roots = intArrayOf(label.id)

    fun prepare(blur: Float?) {
        val stamp = ByteBuffer.allocate(22)
        if (blur != null) stamp.put(0x82.toByte()).putFloat(48f).putFloat(0f).putFloat(blur).putFloat(0f).putInt(Color.RED)
        stamp.rewind()
        with(scene) {
            readShadow(label, stamp)
            indexShadows(false)
        }
        pixels.eraseColor(Color.TRANSPARENT)
    }
    fun draw(blur: Float?) {
        prepare(blur)
        view.draw(Canvas(pixels))
    }
    draw(null)
    val plain = pixels.copy(Bitmap.Config.ARGB_8888, false)

    draw(0f)
    var inkPixels = 0
    for (y in 0 until px(40)) for (x in 0 until px(40)) {
        val ink = plain.getPixel(x, y)
        check(pixels.getPixel(x, y) == ink)
        val shade = pixels.getPixel(x + px(48), y)
        if (Color.alpha(ink) > 200) {
            check(Color.red(shade) == 255 && Color.alpha(shade) > 180) { "Missing glyph shadow at $x,$y" }
            inkPixels++
        } else if (ink == 0) check(shade == 0) { "Shadow outside the glyph at $x,$y" }
    }
    check(inkPixels > 10)
    draw(3f)
    check((0 until px(40)).any { y ->
        (0 until px(40)).any { x ->
            plain.getPixel(x, y) == 0 && Color.alpha(pixels.getPixel(x + px(48), y)) > 20
        }
    }) { "Blur did not reach beyond the glyphs" }
    draw(null)
    check(pixels.sameAs(plain)) { "Cleared shadow still visible" }

    val missing = mutableListOf<String>()
    fun expectShadow(name: String, left: Int, top: Int, right: Int, bottom: Int) {
        if ((px(top) until px(bottom)).none { y ->
            (px(48 + left) until px(48 + right)).any { x ->
                val color = pixels.getPixel(x, y)
                Color.alpha(color) > 60 && Color.red(color) > 240 && Color.blue(color) < 10
            }
        }) missing.add(name)
    }
    label.text = "78 78"
    label.height = 64f
    label.singleLineState = 0
    draw(0f)
    check(label.cachedLayout?.lineCount == 2)
    expectShadow("wrapped line", 0, 32, 40, 64)

    // A bold digit followed by a blue pill.
    label.text = "78"
    label.flags = FLAG_SELECTABLE
    val runs = ByteBuffer.allocate(56).order(ByteOrder.LITTLE_ENDIAN)
    for (weight in listOf(700, 400)) {
        runs.putInt(1).putFloat(26f).putInt(weight)
        repeat(4) { runs.putInt(0) }
    }
    val pill = """[[1,1,"1 0 0 ",3,"","[8](tag:n)",0,4,[65535,65535],null,null,0,0,""]]"""
    scene.setAtoms(label, Base64.getEncoder().encodeToString(runs.array()) + "\n" + pill, false)
    for (selected in listOf(false, true)) {
        if (selected) {
            scene.selection = TextSelection(scene, view, label, null).apply {
                selectLocal(label, SelectedText.between(label.text, 0, 2, null), 0)
            }
            check(scene.highlights(view, label))
        }
        for (blur in listOf(0f, 3f)) {
            draw(blur)
            for (ink in listOf(Color.BLACK, Color.BLUE)) {
                check((0 until px(32)).any { y -> (0 until px(40)).any { x -> pixels.getPixel(x, y) == ink } }) {
                    "Missing foreground ink $ink, selected=$selected blur=$blur"
                }
            }
            expectShadow("bold selected=$selected blur=$blur", 0, 0, 13, 32)
            expectShadow("pill selected=$selected blur=$blur", 19, 0, 34, 32)
        }
    }
    scene.selection = null
    scene.setAtoms(label, null)
    if (android.os.Build.VERSION.SDK_INT >= 31) {
        val glyph = android.graphics.text.TextRunShaper.shapeTextRun(
            "7", 0, 1, 0, 1, 0f, 0f, false, android.graphics.Paint(),
        )
        val run = ExglWire.GlyphRun(
            0, 26f.toBits(), 255, ExglWire.DECO_UNDERLINE or ExglWire.DECO_LINE_THROUGH,
            intArrayOf(glyph.getGlyphId(0)), floatArrayOf(0f, 26f), floatArrayOf(36f), intArrayOf(0), intArrayOf(1),
        )
        val line = ExglWire.DecodedLine(0f, 0f, 26f, 36f, 36f, listOf(run))
        val doc = ExglWire.DecodedDocument(3, listOf(line), "7", false)
        val face = glyph.getFont(0)
        val faces = mapOf(0 to "${face.file!!.path}#${face.ttcIndex}")
        val renderer = GlyphTextRenderer()
        for (blur in listOf(0f, 3f)) {
            prepare(blur)
            check(renderer.draw(Canvas(pixels), scene, label, doc, faces, view.density, false))
            expectShadow("glyph $blur", 0, 4, 16, 15)
            expectShadow("underline $blur", 22, 28, 36, 32)
            expectShadow("strike $blur", 22, 17, 36, 21)
        }
    }
    check(missing.isEmpty()) { "Missing red shadows on $missing" }
}
