package exact.android

import android.content.res.Resources
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path

internal fun testVectorIconReuse() {
    val cache = VectorIconCache<Any>()
    val record = Any()
    var paints = 0
    fun icon(
        source: Any = record,
        width: Float = 42.25f,
        height: Float = 40f,
        dark: Boolean = false,
        ink: Int = -1,
        part: Int = 0,
    ) = cache.raster(source, width, height, dark, ink, part) { paints++ }

    val first = checkNotNull(icon())
    requireHybridEquals(43, first.width, "include the trailing partial pixel")
    requireHybridTrue(icon() === first && paints == 1) { "aliases should share one raster" }
    requireHybridTrue(icon(Any()) !== first && icon(dark = true) !== first && icon(ink = 0) !== first) {
        "geometry, scheme and currentColor must each invalidate pixels"
    }
    requireHybridTrue(icon(part = -1) !== first && icon() === first) {
        "a changed part paint must leave the original variant intact"
    }
    requireHybridTrue(icon(width = 42.5f) !== first && icon(height = 39.75f) !== first) {
        "the viewport can change without the bitmap dimensions changing"
    }
    requireHybridEquals(null, icon(width = 512f), "large vectors stay on the path renderer")
    requireHybridEquals(null, icon(height = Float.NaN), "invalid height cannot allocate a bitmap")
    repeat(32) { icon(ink = it) }
    requireHybridTrue(icon() !== first) { "old variants must be evicted" }
    val last = icon()
    cache.clear()
    requireHybridTrue(icon() !== last) { "scene clear must release rasters" }
}

internal fun testNativeButtonCaption() {
    val scene = SceneState()
    val button = SceneNode(1).apply { kind = KIND_BUTTON; children = intArrayOf(7, 6, 2, 3, 4, 5) }
    val first = SceneNode(2).apply { kind = KIND_TEXT; text = "           Save\t" }
    scene.nodes[2] = first
    scene.nodes[3] = SceneNode(3).apply { kind = KIND_TEXT; text = "draft\n" }
    scene.nodes[4] = SceneNode(4).apply { kind = KIND_TEXT; text = "laid out"; width = 60f }
    scene.nodes[5] = SceneNode(5).apply { kind = KIND_FIELD; text = "private" }
    val icon = SceneNode(6).apply { kind = KIND_IMAGE; imageUrl = "exact-vec:0,0,24,24,1:M0,0Z" }
    scene.nodes[6] = icon
    scene.nodes[7] = SceneNode(7).apply { kind = KIND_TEXT; text = " \t " }
    val caption = scene.buttonCaption(button)
    requireHybridEquals(first, caption.face, "title font")
    requireHybridEquals("Save draft", caption.title.toString(), "native title")
    requireHybridEquals(icon, caption.symbol, "native symbol")
    requireHybridEquals(true, caption.leading, "leading symbol")
    button.children = intArrayOf(2, 3, 4, 5, 6)
    first.text = "Save"
    val name = StringBuilder()
    scene.descendantText(button, name)
    requireHybridEquals("Save draft\n laid out", name.toString(), "accessible name")
    first.flags = FLAG_AX_HIDDEN
    scene.descendantText(button, name.clear())
    requireHybridEquals("draft\n laid out", name.toString(), "hidden from accessibility")
    requireHybridEquals("Save draft", scene.buttonCaption(button).title.toString(), "still visible")
    requireHybridEquals(false, scene.buttonCaption(button).leading, "trailing symbol")
    icon.width = 18f
    requireHybridEquals(null, scene.buttonCaption(button).symbol, "image with its own box")
    icon.width = 0f
    icon.imageUrl = ""
    requireHybridEquals(null, scene.buttonCaption(button).symbol, "unavailable symbol")
    scene.nodes.getValue(3).flags = FLAG_COVERED
    requireHybridEquals("Save", scene.buttonCaption(button).title.toString(), "display none")
    scene.descendantText(button, name.clear())
    requireHybridEquals("laid out", name.toString(), "hidden subtree contributes no name")

    button.kind = KIND_PRESSABLE
    button.children = intArrayOf(4)
    first.flags = 0
    val paragraph = scene.nodes.getValue(4)
    paragraph.text = ""
    paragraph.children = intArrayOf(2, 3)
    first.text = "Re"
    scene.nodes.getValue(3).apply { flags = 0; text = "try\n" }
    scene.descendantText(button, name.clear())
    requireHybridEquals("Retry\n", name.toString(), "inline styles keep words and line breaks intact")
    first.text = "Please "
    scene.nodes[8] = SceneNode(8).apply { kind = KIND_TEXT; text = "Error." }
    button.children = intArrayOf(8, 4)
    scene.descendantText(button, name.clear())
    requireHybridEquals("Error. Please try\n", name.toString(), "separate labels and keep authored spaces")

    val field = SceneNode(9).apply { kind = KIND_FIELD; text = "private"; children = intArrayOf(8) }
    scene.nodes[9] = field
    button.children = intArrayOf(9)
    scene.descendantText(button, name.clear())
    requireHybridEquals("", name.toString(), "field subtree excluded from button name")
    requireHybridEquals("", scene.buttonCaption(button).title.toString(), "field subtree excluded from paint")
    scene.descendantText(field, name.clear())
    requireHybridEquals("", name.toString(), "field root excluded from descendant text")
}

/** At 2 px per dp, "Save" is 40 by 16 px and its symbol 32 px in a button of 200 by 120 px. */
internal fun testButtonCaptionPlaces() {
    val scene = SceneState()
    val button = SceneNode(1).apply { kind = KIND_BUTTON; children = intArrayOf(2, 3) }
    scene.nodes[1] = button
    scene.nodes[2] = SceneNode(2).apply {
        kind = KIND_IMAGE
        imageUrl = "exact-vec:0,0,24,24,1:"
        fontSize = 16f
    }
    scene.nodes[3] = SceneNode(3).apply { kind = KIND_TEXT; text = "Save" }
    val primitives = CanvasPrimitives(
        2f,
        TextMeasurer(2f),
        ExactVectorRenderer(Resources.getSystem().assets),
        ExactThemeState(),
    )
    val column = 3
    val written = 16 shl 3
    val start = 1 shl 10
    val right = 1 shl (3 + 1)
    fun places(traits: Int, gap: Float = 0f, flags: Int = 0, inset: Float = 0f): List<Float> {
        button.flags = flags
        button.fieldHints = FieldHints(traits, 0, right = inset, scrollMarginTop = gap)
        val at = mutableListOf<Float>()
        val canvas = object : Canvas() {
            override fun drawText(text: String, x: Float, y: Float, paint: Paint) {
                requireHybridEquals("Save", text, "the title fits")
                at += listOf(x, y + paint.ascent())
            }

            override fun drawPath(path: Path, paint: Paint) {
                val values = FloatArray(9)
                @Suppress("DEPRECATION")
                Matrix().also { getMatrix(it) }.getValues(values)
                at += listOf(values[Matrix.MTRANS_X], values[Matrix.MTRANS_Y])
            }
        }
        primitives.drawButtonCaption(canvas, scene, button, 200f, 120f, ExactSymbolRenderer(), -1)
        return at
    }
    // The title's left and top, then the symbol's.
    requireHybridEquals(listOf(96f, 52f, 64f, 44f), places(0), "no distance without a gap")
    requireHybridEquals(listOf(102f, 52f, 58f, 44f), places(written, 6f), "the written gap")
    requireHybridEquals(listOf(80f, 68f, 84f, 36f), places(column), "a column without a gap")
    requireHybridEquals(listOf(80f, 74f, 84f, 30f), places(column or written, 6f), "a column with a gap")
    requireHybridEquals(listOf(32f, 52f, 0f, 44f), places(start), "the start is the left side")
    requireHybridEquals(
        listOf(120f, 52f, 160f, 44f),
        places(start or right, flags = FLAG_LAYOUT_RTL, inset = 4f),
        "the start of a page from right to left is the right side",
    )
}
