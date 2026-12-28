package exact.android

import android.graphics.Path
import android.graphics.RectF
import java.text.Bidi
import java.text.BreakIterator
import kotlin.math.roundToInt

/** The lines that Exact shaped for this text, or null while the platform's own lines stand on the screen. */
internal fun SceneState.shapedLines(node: SceneNode, density: Float): ShownLines? =
    tier2.shownDocument(node.id)?.let { ShapedLines(it, selectableText(node), density) }

/** The glyphs count in dp and in UTF-8 bytes, a selection in pixels and in UTF-16 units. */
private class ShapedLines(
    private val doc: ExglWire.DecodedDocument, private val text: String, private val density: Float,
) : ShownLines {
    private val directions by lazy {
        Bidi(text, if (doc.isRtl) Bidi.DIRECTION_RIGHT_TO_LEFT else Bidi.DIRECTION_LEFT_TO_RIGHT)
    }

    private val characters by lazy { BreakIterator.getCharacterInstance().also { it.setText(text) } }

    private fun rtl(at: Int) = at < text.length && directions.getLevelAt(at) and 1 != 0

    /** Go through the characters while [on] holds for the unit and the byte where one begins. */
    private inline fun walk(on: (Int, Int) -> Boolean): Pair<Int, Int> {
        var unit = 0
        var byte = 0
        while (unit < text.length && on(unit, byte)) {
            val character = text.codePointAt(unit)
            unit += Character.charCount(character)
            byte += if (character < 0x80) 1 else if (character < 0x800) 2 else if (character < 0x10000) 3 else 4
        }
        return unit to byte
    }

    private fun byteAt(at: Int) = walk { unit, _ -> unit < at }.second

    private fun unitAt(at: Int) = walk { _, byte -> byte < at }.first

    /** How many characters begin from one unit to another. */
    private fun count(from: Int, to: Int): Int {
        var at = from
        var count = 0
        while (at < to) {
            at = characters.following(at)
            count++
        }
        return count
    }

    /** The place of a byte in its glyphs. Letters that share a glyph have equal parts of it, as in a text field. */
    private fun edge(glyphs: GlyphTextRenderer.Companion.Cluster, byte: Int): Float {
        val from = unitAt(glyphs.start)
        val to = unitAt(glyphs.end)
        val part = (glyphs.right - glyphs.left) * count(from, unitAt(byte).coerceIn(from, to)) / count(from, to).coerceAtLeast(1)
        return if (rtl(from)) glyphs.right - part else glyphs.left + part
    }

    override fun gap(x: Float, y: Float): Int {
        val glyphs = GlyphTextRenderer.clusterAt(doc, x / density, y / density) ?: return 0
        val from = unitAt(glyphs.start)
        val part = ((x / density - glyphs.left) / (glyphs.right - glyphs.left)).coerceIn(0f, 1f)
        var at = from
        repeat(((if (rtl(from)) 1 - part else part) * count(from, unitAt(glyphs.end))).roundToInt()) { at = characters.following(at) }
        return at
    }

    override fun character(x: Float, y: Float): Int {
        val glyphs = GlyphTextRenderer.clusterAt(doc, x / density, y / density) ?: return -1
        val onLine = x / density - glyphs.line.originX in 0f..glyphs.line.used
        return if (onLine && glyphs.start < glyphs.end) unitAt(glyphs.start) else -1
    }

    /** A line break has no glyph. Its caret stands behind the glyph before it, or before the first one. */
    override fun caret(gap: Int, leading: Boolean, out: RectF): Boolean {
        out.setEmpty()
        val glyphs = GlyphTextRenderer.clusterFor(doc, byteAt(if (leading) gap else gap - 1)) ?: return false
        val x = edge(glyphs, byteAt(gap)) * density
        out.set(x, glyphs.line.originY * density, x, (glyphs.line.originY + glyphs.line.height) * density)
        return rtl(unitAt(glyphs.start))
    }

    override fun lines(start: Int, end: Int) = doc.lines.indices

    override fun line(index: Int, out: RectF) {
        val line = doc.lines[index]
        out.set(line.originX * density, line.originY * density, (line.originX + line.used) * density, (line.originY + line.height) * density)
    }

    override fun highlight(start: Int, end: Int, out: Path) {
        out.reset()
        val boxes = GlyphTextRenderer.selectionRects(doc, byteAt(start), byteAt(end), ::edge)
        for (box in boxes) {
            out.addRect(box.left * density, box.top * density, box.right * density, box.bottom * density, Path.Direction.CW)
        }
        if (boxes.isNotEmpty()) return
        // The handles and the menu of a line break alone need a place.
        val caret = RectF().also { caret(start, leading = true, it) }
        out.addRect(caret.left - 1, caret.top, caret.right + 1, caret.bottom, Path.Direction.CW)
    }
}
