package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The lines of a text in colours of their own, on a canvas that records what it draws. */
object TextLineInkTest {
    private const val BLACK = 0xff000000.toInt()
    private const val GREEN = 0xff00ff00.toInt()
    private const val RED = 0xffff0000.toInt()

    private val measurer = TextMeasurer(1f)
    private val scene = SceneState()

    /** What a drawing shows, in its order: letters, and lines with their first and last pixel. */
    private class Recorder : Canvas() {
        val shown = mutableListOf<String>()

        private fun colour(paint: Paint): String? {
            if (paint.color ushr 24 == 0) return null
            // A sharp shadow is a filter that gives every colour its own.
            if (paint.colorFilter != null) return "shadow"
            val name = when (paint.color) {
                BLACK -> "black"
                GREEN -> "green"
                RED -> "red"
                else -> paint.color.toUInt().toString(16)
            }
            return if (paint.shadowLayerRadius > 0f) "shadowed $name" else name
        }

        override fun drawText(text: String, x: Float, y: Float, paint: Paint) {
            shown.add("${colour(paint) ?: return} $text at ${y.toInt()}")
        }

        override fun drawRect(left: Float, top: Float, right: Float, bottom: Float, paint: Paint) {
            shown.add("${colour(paint) ?: return} ${left.toInt()}..${right.toInt()} at ${top.toInt()}")
        }
    }

    /** A black text whose own paint draws the lines in [flags]. */
    private fun text(id: Int, words: String, flags: Int, inks: LineInks?) = SceneNode(id).apply {
        kind = KIND_TEXT
        text = words
        textFlags = 16 or flags
        textColor = BLACK
        lineInks = inks
        scene.nodes[id] = this
    }

    private fun drawn(draw: (Canvas) -> Unit) = Recorder().also(draw).shown

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    private fun primitives() = CanvasPrimitives(
        1f, measurer, unsafe.allocateInstance(ExactVectorRenderer::class.java) as ExactVectorRenderer, ExactThemeState(),
    )

    private fun decoded() {
        fun read(alignment: Int, vararg inks: Int) = text(9, "", 0, LineInks(1, 1)).also {
            it.textAlign = alignment
            val bytes = ByteBuffer.allocate(inks.size * 4).order(ByteOrder.LITTLE_ENDIAN)
            for (ink in inks) bytes.putInt(ink)
            bytes.flip()
            it.readLineInks(bytes)
        }
        val both = read(0x12, GREEN, RED)
        same(LineInks(GREEN, RED) to 2, both.lineInks to both.textAlign, "two colours")
        same(null, read(2).lineInks, "the colours leave with their declaration")
        same(listOf(3, 0, 2, 1), listOf(null, LineInks(1, 1), LineInks(1, 0), LineInks(0, 1)).map { it.plain }, "other lines")
    }

    private fun paragraph() {
        val paragraph = text(1, "", 0, null)
        // The link has a line of its own, in its own colour, which its paint draws.
        val runs = listOf(
            text(2, "read ", 0, LineInks(GREEN, 0)), text(3, "link", 4, null), text(4, "old", 0, LineInks(GREEN, RED)),
        )
        for (run in runs) run.parentId = 1
        paragraph.children = IntArray(runs.size) { runs[it].id }
        same(
            listOf(
                "green 0..50 at 18", "green 90..120 at 18",
                "black read  at 16", "black link at 16", "black 50..90 at 18", "black old at 16",
                "red 90..120 at 11",
            ),
            drawn { primitives().drawParagraph(it, scene, paragraph, 400f, BLACK) }, "a paragraph",
        )
    }

    /** As the platform does for a line in the colour of the letters. */
    private fun highlighted() {
        val paragraph = text(10, "", 0, null)
        val runs = listOf(text(11, "read ", 0, LineInks(GREEN, 0)), text(12, "this", 0, LineInks(GREEN, 0)))
        runs[1].bgColor = RED
        for (run in runs) run.parentId = 10
        paragraph.children = IntArray(runs.size) { runs[it].id }
        same(
            listOf(
                "red 50..90 at 0", "green 0..50 at 18", "green 50..90 at 18", "black read  at 16", "black this at 16",
            ),
            drawn { primitives().drawParagraph(it, scene, paragraph, 400f, BLACK) }, "an underline over a background",
        )
    }

    private fun label() {
        val label = text(5, "sale", 8, LineInks(GREEN, 0))
        val node = drawn { primitives().drawTextFast(it, label, 400f, BLACK, scene) }
        same(listOf("green 0..40 at 18", "black sale at 16"), node, "a label on one line")
        label.lineInks = LineInks(1, RED)
        val struck = drawn { primitives().drawTextFast(it, label, 400f, BLACK, scene) }
        same(listOf("black sale at 16", "red 0..40 at 11"), struck, "a transparent underline")
    }

    private fun wrapped() {
        // The letters' own paint draws the underline, and the strike has a colour.
        val label = text(6, "on sale now", 4, LineInks(0, RED))
        same(
            listOf(
                "black on sale at 16", "black 0..70 at 18", "black now at 36", "black 0..30 at 38",
                "red 0..70 at 11", "red 0..30 at 31",
            ),
            drawn { primitives().drawTextFast(it, label, 80f, BLACK, scene) }, "a label on two lines",
        )
    }

    /** The shadow of a text falls from its coloured lines too. */
    private fun shadowed() {
        fun cast(node: SceneNode, blur: Float) {
            val bytes = ByteBuffer.allocate(22).order(ByteOrder.LITTLE_ENDIAN)
            bytes.put(0x82.toByte()).putFloat(3f).putFloat(3f).putFloat(blur).putFloat(0f).putInt(RED).put(0).flip()
            with(scene) { readShadow(node, bytes) }
        }
        val label = text(7, "sale", 0, LineInks(GREEN, 0))
        val lines = listOf("shadow 0..40 at 18", "shadow sale at 16", "green 0..40 at 18", "black sale at 16")
        cast(label, 0f)
        same(lines, drawn { primitives().drawTextFast(it, label, 400f, BLACK, scene) }, "a sharp shadow")
        cast(label, 4f)
        same(
            listOf("shadowed green 0..40 at 18", "shadowed black sale at 16"),
            drawn { primitives().drawTextFast(it, label, 400f, BLACK, scene) }, "a blurred shadow",
        )
        val paragraph = text(8, "on sale", 0, LineInks(GREEN, 0))
        cast(paragraph, 0f)
        same(
            listOf(
                "shadow 0..20 at 18", "shadow 0..40 at 38", "shadow on at 16", "shadow sale at 36",
                "green 0..20 at 18", "green 0..40 at 38", "black on at 16", "black sale at 36",
            ),
            drawn { primitives().drawTextFast(it, paragraph, 40f, BLACK, scene) }, "a sharp shadow on two lines",
        )
    }

    @JvmStatic
    fun main(args: Array<String>) {
        decoded()
        paragraph()
        highlighted()
        label()
        wrapped()
        shadowed()
        println("TextLineInkTest passed")
    }
}
