// Android's own layout of wrapped lines, on an emulator or a phone. README.md beside this file builds and installs it.
//     adb shell am instrument -w org.exact.lineheight/exact.android.LineHeightTest
package exact.android

import android.app.Activity
import android.app.Instrumentation
import android.content.Context
import android.content.res.Configuration
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.os.Build
import android.os.Bundle
import android.text.Layout
import android.text.StaticLayout
import android.text.TextPaint
import android.util.TypedValue
import android.view.View.MeasureSpec
import android.widget.EditText
import android.widget.FrameLayout
import android.widget.TextView
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.ceil
import kotlin.math.roundToInt

internal fun checkRunBackground(draw: CanvasPrimitives) {
    val scene = SceneState()
    val label = SceneNode(1).apply {
        kind = KIND_TEXT
        children = intArrayOf(2, 3, 4)
    }
    for (id in intArrayOf(2, 5, 4)) {
        scene.nodes[id] = SceneNode(id).apply {
            kind = KIND_TEXT
            text = "M M"
            parentId = if (id == 5) 3 else 1
        }
    }
    scene.nodes[3] = SceneNode(3).apply {
        kind = KIND_TEXT
        parentId = 1
        children = intArrayOf(5)
        bgColor = Color.CYAN
    }
    val bitmap = Bitmap.createBitmap(512, 128, Bitmap.Config.ARGB_8888)
    draw.drawParagraph(Canvas(bitmap), scene, label, bitmap.width.toFloat(), Color.BLACK)
    val layout = checkNotNull(label.cachedLayout)
    fun middle(offset: Int): Int {
        val x = (layout.getPrimaryHorizontal(offset) + layout.getPrimaryHorizontal(offset + 1)) / 2
        return bitmap.getPixel(x.toInt(), layout.height / 2)
    }
    check(middle(1) == Color.TRANSPARENT && middle(4) == Color.CYAN && middle(7) == Color.TRANSPARENT)
    bitmap.recycle()
}

private class Run(val text: String, val size: Float = 32f, val family: Int = 8, val weight: Int = 400)

private typealias Box = Pair<Int, Int>

/** Each line of a paragraph takes the largest ascent and descent of its fonts, half of each line gap with them. */
internal fun checkParagraphs(draw: CanvasPrimitives, measurer: PlanTextMeasurer, density: Float, failures: MutableList<String>) {
    // Poppins has 1.05, 0.35 and 0.1 em, and Roboto about 0.93, 0.24 and none.
    val (large, normal, small) = listOf(35 to 13, 18 to 7, 14 to 6)
    val roboto = 30 to 8
    fun union(a: Box, b: Box) = maxOf(a.first, b.first) to maxOf(a.second, b.second)
    val shared = listOf(Run("One two "), Run("three four", weight = 600))
    val cases = listOf(
        Triple(shared, 32f, List(4) { large }),
        Triple(shared, 16f, List(4) { large }),
        Triple(listOf(Run("One two "), Run("three four", 13f)), 32f, List(3) { large }),
        Triple(listOf(Run("One\n", 16f), Run("two", 32f), Run("\nthree", 16f)), 16f, listOf(normal, large, normal)),
        Triple(listOf(Run("One\n", 16f), Run("two", 32f, family = 0), Run("\nthree", 16f)), 16f,
            listOf(normal, union(normal, roboto), normal)),
        // The larger word wraps to the line that a clamp hides.
        Triple(listOf(Run("One two three one two three ", 13f), Run("four", 32f)), 13f,
            listOf(small, small, large)),
    )
    for ((runs, size, boxes) in cases) for (clamp in listOf(0, 2)) {
        val scene = SceneState()
        val label = SceneNode(1).apply {
            kind = KIND_TEXT
            fontSize = size
            fontFamily = 8
            maxLines = clamp
            textFlags = 128 // end the last line in an ellipsis
            children = IntArray(runs.size) { it + 2 }
        }
        val records = ByteBuffer.allocate(runs.size * 18).order(ByteOrder.LITTLE_ENDIAN)
        var end = 0
        runs.forEachIndexed { index, run ->
            scene.nodes[index + 2] = SceneNode(index + 2).apply {
                kind = KIND_TEXT
                parentId = 1
                text = run.text
                fontSize = run.size
                fontFamily = run.family
                fontWeight = run.weight
            }
            end += run.text.length
            records.putInt(end).putFloat(run.size).putShort(run.weight.toShort()).putShort(run.family.toShort())
                .put(0).put(0).putFloat(0f)
        }
        val text = runs.joinToString("") { it.text }
        fun height(limit: Int) = FloatArray(3).also {
            measurer.measureRuns(text, size, 400, 8, false, 0f, 0f, false, 110f, limit, it, records.array())
        }[1]

        draw.drawParagraph(null, scene, label, 110 * density, Color.BLACK)
        val layout = checkNotNull(label.cachedLayout)
        val baselines = (0 until layout.lineCount).map { layout.getLineBaseline(it) }
        val name = "density=$density paragraph of ${runs.map { it.size }} in $size clamped to $clamp"
        var bottom = 0
        val expected = (if (clamp == 0) boxes else boxes.take(clamp)).map { (above, below) ->
            val baseline = bottom + above
            bottom = baseline + below
            (baseline * density).roundToInt()
        }
        if (baselines != expected) failures.add("$name drew $baselines, not $expected")
        if (height(clamp) != bottom.toFloat() || layout.height != (bottom * density).roundToInt()) {
            failures.add("$name measured ${height(clamp)}, drew ${layout.height} px, not $bottom dp")
        }
        val trimmed = height(clamp or Int.MIN_VALUE)
        if (trimmed != baselines.last() / density) failures.add("$name trimmed at $trimmed, drew $baselines")
    }
}

/** The editors of [scene] as the app's host lays them out. */
internal class Editors(context: Context, scene: SceneState, fonts: ExactFontRegistry?, density: Float) {
    private val own = context.createConfigurationContext(
        Configuration(context.resources.configuration).apply { densityDpi = (160 * density).roundToInt() },
    )
    private val root = FrameLayout(own)
    private val host = ExactFieldHost(
        own, own.packageName, root, scene, null, fonts = fonts,
        onDispatchText = { _, _, _, _, _, _ -> }, onDispatchEnd = { _, _, _, _, _, _ -> },
        onDispatchFocus = { _, _, _, _ -> },
    )

    fun layout() {
        host.sync(false)
        val size = MeasureSpec.makeMeasureSpec(20_000, MeasureSpec.EXACTLY)
        root.measure(size, size)
        root.layout(0, 0, 20_000, 20_000)
    }

    fun view(id: Int) = host.bindings.getValue(id).view
}

/**
 * An editor's lines stand where a label's do, also with glyphs of taller fonts on one. They fill the box without
 * scrolling, and the caret keeps the height that the platform gives it.
 */
internal fun checkEditors(
    context: Context, fonts: ExactFontRegistry, measurer: TextMeasurer, density: Float, failures: MutableList<String>,
) {
    for (size in listOf(14f, 16f, 17f, 32f)) for (family in listOf(8, 0)) for (padding in listOf(0f, 8f)) {
        val paint = measurer.paintFor(size, 400, family, false, false, 0f)
        val box = paint.lineBox(density)
        val node = SceneNode(1).apply {
            kind = KIND_FIELD
            flags = FLAG_EDITABLE or FLAG_FIELD_MULTILINE
            fontSize = size
            fontFamily = family
            width = 200f
            height = 3 * (box.above + box.below) + 2 * padding
            fieldHints = FieldHints(0, 0, top = padding, bottom = padding)
        }
        val scene = SceneState().apply {
            roots = intArrayOf(node.id)
            nodes[node.id] = node
            editableIds.add(node.id)
        }
        val editors = Editors(context, scene, fonts, density)
        // An authored height leaves a fixed text area to the platform. Without one it gets its own lines back.
        for ((lineHeight, text) in listOf(0f to "H\nH\nH", 20f to "H\nH\nH", 0f to "H\nH\u1019\u103C\u102D\uD83E\uDDE9\nH")) {
            node.lineHeight = lineHeight
            node.text = text
            scene.revision++
            editors.layout()
            val edit = editors.view(node.id)
            val plain = EditText(edit.context).apply {
                setSingleLine(false)
                background = null
                includeFontPadding = false
                setPadding(0, 0, 0, 0)
                setTextSize(TypedValue.COMPLEX_UNIT_PX, paint.textSize)
                typeface = paint.typeface
                setText(text)
                measure(MeasureSpec.makeMeasureSpec(edit.width, MeasureSpec.EXACTLY), MeasureSpec.UNSPECIFIED)
                layout(0, 0, measuredWidth, measuredHeight)
            }
            val name = "density=$density editor of $size in $family, padding $padding, $lineHeight, ${text.length}"
            val own = family == 8 && lineHeight == 0f
            if (edit.paddingBottom < 0 || edit.paddingTop < 0) failures.add("$name has a negative inset")
            if (own && edit.canScrollVertically(1)) {
                failures.add("$name scrolls ${edit.layout.height} px in ${edit.height}, insets ${edit.paddingTop} and ${edit.paddingBottom}")
            }
            val top = (padding * density).roundToInt()
            for (line in 0 until 3) {
                fun caret(view: TextView) = view.layout.getLineBottom(line, false) - view.layout.getLineTop(line)
                val fallback = line == 1 && text.length > 5
                if (Build.VERSION.SDK_INT >= 34 && !fallback && caret(edit) != caret(plain)) {
                    failures.add("$name has a caret of ${caret(edit)} px in line $line, not ${caret(plain)}")
                }
                if (!own) {
                    val moved = edit.paddingTop - top + edit.layout.getLineBaseline(line) - plain.layout.getLineBaseline(line)
                    if (moved != 0) failures.add("$name moved line $line by $moved px")
                    continue
                }
                val want = top + ((line * (box.above + box.below) + box.above) * density).roundToInt()
                val drawn = edit.paddingTop + edit.layout.getLineBaseline(line)
                if (kotlin.math.abs(drawn - want) > 1) failures.add("$name draws line $line at $drawn px, not $want")
            }
        }
    }
}

private val gap = Float.fromBits(Int.MIN_VALUE or (4 * 64))

private fun checkSpacing(
    context: Context, fonts: ExactFontRegistry, draw: CanvasPrimitives, measurer: TextMeasurer,
    density: Float, failures: MutableList<String>,
) {
    val room = (4 * density).toInt()
    for (family in listOf(0, 8)) {
        val paint = measurer.paintFor(16f, 400, family, false, false, 0f)
        fun measure(text: String, line: Float, limit: Int = 0) = FloatArray(3).also {
            measurer.measure(text, 16f, 400, family, false, line, 0f, false, 300f, limit, it)
        }
        fun expect(ok: Boolean, message: String) {
            if (!ok) failures.add("density=$density family=$family $message")
        }
        val canvas = Canvas()
        val latin = SceneNode(1).apply {
            text = "Café – don’t"
            fontSize = 16f
            fontFamily = family
        }
        draw.drawTextFast(canvas, latin, 300 * density, Color.BLACK)
        expect(latin.cachedLayout == null, "Latin label needed a layout")
        for (text in listOf("山", "One\n山\nthree")) {
            val normal = measure(text, 0f)
            val spaced = measure(text, gap)
            val count = text.count { it == '\n' }
            expect(spaced[1] == normal[1] + count * 4 && spaced[2] == normal[2],
                "gap changed ${normal.toList()} to ${spaced.toList()}")
            val node = SceneNode(1).apply {
                kind = KIND_TEXT
                this.text = text
                fontFamily = family
                fontSize = 16f
                lineHeight = gap
                width = 300f
                textAlign = 1
            }
            draw.drawTextFast(canvas, node, node.width * density, Color.BLACK)
            if (family == 8 && Build.VERSION.SDK_INT < 33) continue
            val layout = node.cachedLayout
            if (layout == null) {
                failures.add("missing fallback layout at $density in $family")
                continue
            }
            if (count == 0) {
                expect(draw.linesOf(node, Color.BLACK) { _, _ -> } === layout, "selection rebuilt the label")
                val cache = TextMeasurer::class.java.getDeclaredField("drawPaints").apply { isAccessible = true }
                val paints = cache.get(measurer) as MutableMap<*, *>
                paints.clear()
                draw.drawTextFast(canvas, node, node.width * density, Color.BLACK)
                expect(paints.isEmpty(), "redrawing a cached layout requested another paint")
            }
            val reference = StaticLayout.Builder.obtain(text, 0, text.length, paint, layout.width)
                .setIncludePad(false).setUseLineSpacingFromFallbacks(true).build()
            val last = layout.getLineBaseline(count)
            val trimmed = measure(text, gap, Int.MIN_VALUE)
            expect(trimmed[1] == last / density && trimmed[2] == layout.getLineBaseline(0) / density,
                "trimmed at ${trimmed.toList()} for last baseline $last")
            if (family == 0) {
                expect(normal[1] == ceil(reference.height / density) &&
                    last == reference.getLineBaseline(count) + count * room, "fallback differs from StaticLayout")
            } else {
                val above = maxOf(18, (reference.getLineAscent(count / 2) / -density).roundToInt())
                val height = count * 25 + above + 7
                expect(normal[1] == height.toFloat() && layout.height == (height * density).roundToInt() + count * room,
                    "fallback height ${normal[1]}, expected $height")
            }
        }
        val pair = "H\nH"
        for (grows in listOf(true, false)) {
            val node = SceneNode(1).apply {
                kind = KIND_FIELD
                flags = FLAG_EDITABLE or FLAG_FIELD_MULTILINE
                text = pair
                fontSize = 16f
                fontFamily = family
                width = 200f
                height = measure(pair, gap)[1]
                fieldHints = FieldHints(if (grows) CONTENT_SIZING_BIT else 0, 0)
            }
            val scene = SceneState().apply {
                roots = intArrayOf(node.id)
                nodes[node.id] = node
                editableIds.add(node.id)
            }
            val editors = Editors(context, scene, fonts, density)
            fun lastBaseline(line: Float): Int {
                node.lineHeight = line
                scene.revision++
                editors.layout()
                val edit = editors.view(node.id)
                expect(edit.maxLines != 1, "growing=$grows clipped second line in ${edit.height} px")
                return edit.layout.getLineBaseline(1)
            }
            val normal = lastBaseline(0f)
            val moved = lastBaseline(gap) - normal
            expect(moved == room && lastBaseline(0f) == normal, "growing=$grows second line moved $moved px")
        }
    }
}

class LineHeightTest : Instrumentation() {
    override fun onCreate(arguments: Bundle?) {
        Native.ensureLoaded()
        val plan = context.assets.open("height.plan").use { it.readBytes() }
        val fonts = ExactFontRegistry(context.assets)
        val failures = mutableListOf<String>()
        for (density in listOf(1f, 1.5f, 2f, 2.625f, 2.75f, 2.875f, 3f, 3.5f, 4f)) {
            for (registry in listOf(fonts, null)) {
                val measurer = PlanTextMeasurer(density, registry, null)
                val draw = CanvasPrimitives(density, measurer, ExactVectorRenderer(context.assets), ExactThemeState())
                checkRunBackground(draw)
                val scene = measure(plan, measurer)
                val nodes = scene.nodes.values.filter { it.kind == KIND_TEXT || it.kind == KIND_FIELD }
                check(nodes.size == 21)
                if (registry != null) {
                    checkSpacing(targetContext, registry, draw, measurer, density, failures)
                    checkNormalLines(draw, nodes, density, failures)
                    checkParagraphs(draw, measurer, density, failures)
                    checkEditors(targetContext, registry, measurer, density, failures)
                }
                val editors = Editors(targetContext, scene, registry, density).apply { layout() }
                for (node in nodes.filter { ' ' in it.text }) {
                    val paint = measurer.drawPaintFor(node, if (node.hasTextColor) node.textColor else Color.BLACK)
                    val metrics = paint.fontMetricsInt
                    val natural = metrics.descent - metrics.ascent
                    val gap = metrics.leading
                    check((gap > 0) == (registry != null && node.fontFamily == 8))
                    val frame = (node.height * density).roundToInt()
                    val width = node.width * density
                    val field = node.kind == KIND_FIELD
                    val line = if (node.lineHeight > 0f) node.lineHeight else paint.normalLine(density)
                    val pitch = if (line > 0f) (line * density).roundToInt() else natural
                    val tight = pitch < natural
                    val lines = node.text.count { it == ' ' } + 1
                    if (registry != null && lines == 11 && density == 2f) check(natural == 36 && gap == 0)
                    val layout = if (field) {
                        editorLayout(editors.view(node.id), density, failures)
                    } else {
                        checkLabel(draw, measurer, node, paint, density, frame, tight, failures)
                        checkNotNull(node.cachedLayout)
                    }
                    val advance = if (tight && !field) pitch - gap else pitch
                    val correctPitch = (1 until layout.lineCount).all { i ->
                        layout.getLineBaseline(i) - layout.getLineBaseline(i - 1) == advance
                    }
                    val heightDp = if (line > 0f) lines * line else layout.height / density
                    val fixed = field && !node.growsWithContent
                    val requested = if (fixed) frame else (ceil(heightDp) * density).roundToInt()
                    val expected = if (tight) requested else maxOf(requested, layout.height)
                    if (!correctPitch || layout.lineCount != lines || frame != expected) {
                        failures.add("density=$density gap=$gap kind=${node.kind} lineHeight=${node.lineHeight} " +
                            "lines=${layout.lineCount} pitch=$advance frame=$frame expected=$expected layout=${layout.height}")
                    }
                }
            }
        }
        val code = if (failures.isEmpty()) Activity.RESULT_OK else Activity.RESULT_CANCELED
        finish(code, Bundle().apply { putString("result", failures.joinToString("\n").ifEmpty { "passed" }) })
    }

    // At 32 dp Poppins has a normal line of 34 + 11 + 3 dp.
    private fun checkNormalLines(
        draw: CanvasPrimitives, nodes: List<SceneNode>, density: Float, failures: MutableList<String>,
    ) {
        val name = nodes.single { it.kind == KIND_FIELD && it.text == "One" }
        if (name.height != 48f) failures.add("density=$density input is ${name.height} dp high")
        val labels = nodes.filter { it.kind == KIND_TEXT && it.fontSize == 32f }.groupBy { it.text }
        check(labels.size == 2)
        for ((text, pair) in labels) {
            check(pair.map { it.lineHeight }.toSet() == setOf(48f, 0f))
            val (first, second) = pair.map { node ->
                val width = node.width * density
                val height = (node.height * density).roundToInt()
                Bitmap.createBitmap(ceil(width).toInt(), height, Bitmap.Config.ARGB_8888).also {
                    draw.drawTextFast(Canvas(it), node, width, Color.BLACK)
                }
            }
            if (!first.sameAs(second)) {
                failures.add("density=$density normal line of \"$text\": ${pair[1].height} dp, expected ${pair[0].height}")
            }
            first.recycle()
            second.recycle()
        }
    }

    private fun checkLabel(
        draw: CanvasPrimitives, measurer: TextMeasurer, node: SceneNode, paint: TextPaint,
        density: Float, frame: Int, tight: Boolean, failures: MutableList<String>,
    ) {
        val width = node.width * density
        val w = ceil(width).toInt()
        val pitch = (node.lineHeight * density).roundToInt()
        val bitmap = Bitmap.createBitmap(w, frame + pitch, Bitmap.Config.ARGB_8888)
        draw.drawTextFast(Canvas(bitmap), node, width, Color.BLACK)
        if (tight) {
            val reference = tightLabel(node, paint, density, w, bitmap.height)
            if (!bitmap.sameAs(reference)) failures.add("tight label at $density with pitch $pitch changed")
            reference.recycle()
        }
        if (node.lineHeight == 1f && density == 2.625f) {
            val out = FloatArray(3)
            measurer.measure(node.text, 13f, 400, node.fontFamily, false, 1f, 0f, false, 46f, 0, out)
            val pixels = IntArray(w * frame)
            bitmap.getPixels(pixels, 0, w, 0, 0, w, frame)
            if (out[2] != 2f || pixels.none { it != 0 }) failures.add("missing tight label or wrong baseline")
        }
        if (paint.fontMetricsInt.leading > 0 && node.lineHeight == 20f && (density == 2.625f || density == 2.875f)) {
            val below = IntArray(w * pitch)
            bitmap.getPixels(below, 0, w, 0, frame, w, pitch)
            if (below.any { Color.alpha(it) >= 128 }) failures.add("ink below frame at $density")
        }
        bitmap.recycle()
    }

    private fun tightLabel(node: SceneNode, paint: TextPaint, density: Float, width: Int, height: Int): Bitmap {
        val target = node.lineHeight * density
        val add = target.roundToInt() - paint.getFontMetricsInt(null)
        val layout = StaticLayout.Builder.obtain(node.text, 0, node.text.length, paint, width)
            .setIncludePad(false).setLineSpacing(add.toFloat(), 1f).build()
        val bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bitmap)
        canvas.translate(0f, (target - (paint.descent() - paint.ascent())) / 2f)
        layout.draw(canvas)
        return bitmap
    }

    private fun measure(plan: ByteArray, measurer: TextMeasurer): SceneState {
        val handle = Native.createWithKept(plan, null, 390f, 5000f, 16f, 0f, 0f, 0f, 0f, false, measurer)
        check(handle != 0L)
        try {
            return SceneState().apply { applyDelta(checkNotNull(Native.takeDelta(handle))) }
        } finally {
            Native.destroy(handle)
        }
    }

    private fun editorLayout(edit: GrowingEditText, density: Float, failures: MutableList<String>): Layout {
        val layout = checkNotNull(edit.layout)
        if (edit.maxLines != Int.MAX_VALUE || edit.canScrollVertically(1)) {
            failures.add("density=$density frame=${edit.height} lineHeight=${edit.lineHeight} grows=${edit.contentSized} " +
                "lines=${layout.lineCount} of ${edit.maxLines} layout=${layout.height} below ${edit.paddingTop}")
        }
        return layout
    }
}
