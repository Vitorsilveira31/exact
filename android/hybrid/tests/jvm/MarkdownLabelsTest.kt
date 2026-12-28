package exact.android

import android.text.SpannableStringBuilder
import android.text.TextPaint
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64

/** The styles of a Markdown text in an app without inline atoms. */
object MarkdownLabelsTest {
    private class Style(val length: Int, val weight: Int = 400, val italic: Int = 0, val decoration: Int = 0)

    private fun wire(vararg styles: Style): String {
        val bytes = ByteBuffer.allocate(styles.size * 28).order(ByteOrder.LITTLE_ENDIAN)
        for (style in styles) {
            bytes.putInt(style.length).putFloat(16f).putInt(style.weight)
                .putInt(0).putInt(style.italic).putInt(0).putInt(style.decoration)
        }
        return Base64.getEncoder().encodeToString(bytes.array())
    }

    private fun tail(wire: String): ByteBuffer {
        val body = wire.toByteArray()
        val bytes = ByteBuffer.allocate(21 + body.size).order(ByteOrder.LITTLE_ENDIAN)
        bytes.put("ATOM".toByteArray()).putInt(0).putInt(1).putInt(7).put(0).putInt(body.size).put(body)
        return bytes.also { it.flip() }
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val node = SceneNode(7).apply {
            kind = KIND_TEXT
            text = "Café au lait"
        }
        val scene = SceneState().apply { nodes[node.id] = node }
        scene.readAtoms(tail(wire(Style(5), Style(3, weight = 700), Style(4, italic = 1))))
        val runs = ArrayList<Pair<TextRun, TextPaint>>()
        val styled = SpannableStringBuilder().append("Order: ")
        checkNotNull(node.atoms).append(styled, node.text, 0) { run -> LabelPaint(0).also { runs.add(run to it) } }
        check(styled.toString() == "Order: " + node.text)
        val spans = styled.getSpans(0, styled.length, InlineStyle::class.java).associate { span ->
            styled.toString().substring(styled.getSpanStart(span), styled.getSpanEnd(span)) to
                runs.single { it.second === span.style }.first
        }
        check(spans.mapValues { it.value.weight to it.value.italic } == mapOf(
            "Café " to (400 to false), "au " to (700 to false), "lait" to (400 to true),
        )) { "the faces of the words: ${spans.keys}" }

        // The next text has one style, and the one after it none.
        scene.readAtoms(tail(wire(Style(12, weight = 700))))
        check(node.atomPaint(TextMeasurer(1f), 0) != null)
        // Without `text-decoration` in the app, the label's own paint draws the line through its only run.
        check(!TEXT_DECORATION)
        val measurer = TextMeasurer(1f)
        for (decoration in listOf(2, 0)) {
            scene.readAtoms(tail(wire(Style(12, decoration = decoration))))
            check(node.atomPaint(measurer, 0)?.isStrikeThruText == (decoration == 2)) { "decoration $decoration" }
        }
        scene.removeAtoms(node)
        check(node.atomPaint(TextMeasurer(1f), 0) == null)
    }
}
