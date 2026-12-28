package exact.android

import android.annotation.TargetApi
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Typeface
import android.os.Build
import android.os.LocaleList
import android.text.Editable
import android.text.NoCopySpan
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.TextDirectionHeuristics
import android.text.TextPaint
import android.view.KeyEvent
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.ExtractedText
import android.view.inputmethod.ExtractedTextRequest
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputConnectionWrapper
import android.view.inputmethod.InputMethodManager
import android.view.inputmethod.SurroundingText
import android.widget.EditText
import org.json.JSONArray

internal object AtomNative {
    /** Rows of the start, the end, the look, the label and the name of each atom of a field's text. */
    @JvmStatic external fun tokens(source: String, kinds: String, faces: String): String
}

/** What a pill of a field covers: its characters, the index of what draws it, its label and its name. */
internal class Token(row: JSONArray) {
    val range = row.getInt(0) until row.getInt(1)
    val look = row.getInt(2)
    val label: String = row.getString(3)
    val name: String = row.getString(4)
}

/** What a field's atoms look like: a row for each kind, then for each face (LLP 1045.000). */
internal class FieldAtoms(
    wire: String, private val dark: Boolean, private val read: (String, String, String) -> String = AtomNative::tokens,
) {
    private val table = JSONArray(wire)
    private val rows: List<JSONArray> = table.getJSONArray(2).let { rows -> List(rows.length(), rows::getJSONArray) }

    fun tokens(text: String): List<Token> {
        val found = JSONArray(read(text, table.getString(0), table.getString(1)))
        return List(found.length()) { Token(found.getJSONArray(it)) }
    }

    /** A row has the room beside the label in text of size 0 and of size 1. It grows evenly between them. */
    fun atom(look: Int, size: Float, name: String): Atom {
        val row = rows[look]
        val (none, one) = listOf(2, 13).map { checkNotNull(AtomRoom.read(row.getString(it))) }
        fun at(length: (AtomRoom) -> Float) = length(none) + (length(one) - length(none)) * size
        return Atom(row, dark, size, AtomRoom(at { it.inset }, at { it.icon }, at { it.gap }, ""), name)
    }

    fun looks(size: Float): List<Atom> = rows.indices.map { atom(it, size, "") }
}

/** What a pill is drawn from. A pill that is still the same keeps its span, so its line is not laid out again. */
private data class PillStyle(
    val atoms: FieldAtoms, val look: Int, val label: String, val name: String, val rtl: Boolean,
    val size: Float, val font: Typeface?, val spacing: Float, val locales: LocaleList, val ink: Int, val limit: Int,
)

/** Draws a pill over its source, which stays in the editor. The clipboard receives the source alone. */
private class PillSpan(val style: PillStyle, paint: TextPaint, density: Float, atom: Atom, icons: AtomIcons?) :
    AtomSpan(paint, atom.room, style.label, style.limit, density, atom, icons), NoCopySpan {
    init {
        rtl = style.rtl
        if (Build.VERSION.SDK_INT >= 30) contentDescription = style.name
    }
}

/** The pill with [at] between its ends. */
private fun Spanned.pillAround(at: Int): IntRange? =
    pills(at, at).map(::rangeOf).firstOrNull { at > it.first && at <= it.last }

private fun Spanned.pills(start: Int, end: Int): Array<PillSpan> = getSpans(start, end, PillSpan::class.java)

private fun Spanned.rangeOf(pill: PillSpan): IntRange = getSpanStart(pill) until getSpanEnd(pill)

/** An editor that takes each pill as one unit (LLP 1045.000). */
internal open class PillEditText(context: Context) : EditText(context) {
    /** Undo and Redo write back what was there, which can be part of a token that is a pill now. */
    private var restoring = false
    private var before: IntRange? = null
    /** The text, the looks and the style that the pills were last read for. */
    private var pillsFor: List<Any?>? = null

    init {
        setEditableFactory(object : Editable.Factory() {
            override fun newEditable(source: CharSequence): Editable = PillText(source).also { pillsFor = null }
        })
    }

    /** Takes all of each pill that an edit would cut. Text put inside a pill goes after it. */
    private inner class PillText(source: CharSequence) : SpannableStringBuilder(source) {
        override fun replace(start: Int, end: Int, tb: CharSequence, tbstart: Int, tbend: Int): SpannableStringBuilder {
            // The pills go with the text, also when the same text comes back.
            if (start == 0 && end == length) pillsFor = null
            val last = if (restoring) null else pillAround(end)
            val first = if (restoring || start == end) last else pillAround(start)
            val from = if (start == end) last?.let { it.last + 1 } else first?.first
            return super.replace(from ?: start, last?.let { it.last + 1 } ?: end, tb, tbstart, tbend)
        }
    }

    override fun onTextContextMenuItem(id: Int): Boolean {
        restoring = id == android.R.id.undo || id == android.R.id.redo
        try {
            return super.onTextContextMenuItem(id)
        } finally {
            restoring = false
        }
    }

    override fun onSelectionChanged(start: Int, end: Int) {
        super.onSelectionChanged(start, end)
        passPills(start, end)
    }

    private fun passPills(start: Int, end: Int) {
        val text = text ?: return
        if (start < 0 || end < 0) return
        val (from, to) = text.whole(start, end, before ?: start..end)
        before = from..to
        if (from != start || to != end) setSelection(from, to)
    }

    /**
     * A caret stops only at a pill's ends, and a selection holds a pill or leaves it out. An end that
     * steps from a pill's edge, while the other end stays, goes to the pill's other edge.
     */
    private fun Spanned.whole(start: Int, end: Int, old: IntRange): Pair<Int, Int> {
        fun land(at: Int, was: Int?, rightward: Boolean): Int {
            val pill = pillAround(at) ?: return at
            val right = pill.last + 1
            return if (was != pill.first && (was == right || !rightward)) pill.first else right
        }
        if (start == end) return land(start, old.first.takeIf { it == old.last }, true).let { it to it }
        val forward = start < end
        return land(start, old.first.takeIf { end == old.last }, !forward) to
            land(end, old.last.takeIf { start == old.first }, forward)
    }

    /** Backspace or Delete beside a pill selects it, so that one key does not delete a whole name. */
    private fun selectBeside(forward: Boolean): Boolean {
        val text = text ?: return false
        val at = selectionStart
        if (at != selectionEnd || keyListener == null || BaseInputConnection.getComposingSpanStart(text) >= 0) return false
        val pill = text.pills(at, at).map { text.rangeOf(it) }.firstOrNull { at == if (forward) it.first else it.last + 1 }
            ?: return false
        setSelection(pill.first, pill.last + 1)
        return true
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        val deletes = keyCode == KeyEvent.KEYCODE_DEL || keyCode == KeyEvent.KEYCODE_FORWARD_DEL
        if (deletes && event.hasNoModifiers() && selectBeside(keyCode == KeyEvent.KEYCODE_FORWARD_DEL)) return true
        return super.onKeyDown(keyCode, event)
    }

    override fun onCreateInputConnection(outAttrs: EditorInfo): InputConnection? {
        val base = super.onCreateInputConnection(outAttrs) ?: return null
        val text = text
        if (Build.VERSION.SDK_INT >= 30 && text != null && text.pills(0, text.length).isNotEmpty()) {
            outAttrs.setInitialSurroundingText(unread(text, 0))
        }
        return PillConnection(base)
    }

    /** Shows the keyboard no word where a pill is, which it could mark, correct or complete. */
    private inner class PillConnection(base: InputConnection) : InputConnectionWrapper(base, true) {
        override fun deleteSurroundingText(before: Int, after: Int) =
            besides(before, after) || super.deleteSurroundingText(before, after)

        override fun deleteSurroundingTextInCodePoints(before: Int, after: Int) =
            besides(before, after) || super.deleteSurroundingTextInCodePoints(before, after)

        private fun besides(before: Int, after: Int) = before + after == 1 && selectBeside(forward = after == 1)

        override fun getTextBeforeCursor(n: Int, flags: Int): CharSequence? =
            super.getTextBeforeCursor(n, flags)?.let { unread(it, minOf(selectionStart, selectionEnd) - it.length) }

        override fun getTextAfterCursor(n: Int, flags: Int): CharSequence? =
            super.getTextAfterCursor(n, flags)?.let { unread(it, maxOf(selectionStart, selectionEnd)) }

        override fun getExtractedText(request: ExtractedTextRequest?, flags: Int): ExtractedText? =
            super.getExtractedText(request, flags)?.also { it.text = unread(it.text ?: return@also, it.startOffset) }

        @TargetApi(31)
        override fun getSurroundingText(before: Int, after: Int, flags: Int): SurroundingText? =
            super.getSurroundingText(before, after, flags)?.let {
                SurroundingText(unread(it.text, it.offset), it.selectionStart, it.selectionEnd, it.offset)
            }
    }

    /** The part of the text from [from], with an object replacement character for each one of a pill's source. */
    private fun unread(part: CharSequence, from: Int): CharSequence {
        val text = text ?: return part
        val pills = text.pills(from, from + part.length)
        if (pills.isEmpty()) return part
        val shown = StringBuilder(part)
        for (pill in pills) for (at in text.rangeOf(pill)) if (at - from in shown.indices) shown[at - from] = PLACE
        return shown
    }

    // Android draws the highlight below the text, where a filled pill hides it.
    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val text = text ?: return
        val from = minOf(selectionStart, selectionEnd)
        val to = maxOf(selectionStart, selectionEnd)
        if (!isFocused || from == to) return
        val brush = Paint().apply { color = highlightColor }
        canvas.save()
        // The text of a scrolled editor stops at its padding.
        canvas.clipRect(
            scrollX + compoundPaddingLeft, scrollY + extendedPaddingTop,
            scrollX + width - compoundPaddingRight, scrollY + height - extendedPaddingBottom,
        )
        for (pill in text.pills(from, to)) {
            val range = text.rangeOf(pill)
            if (range.first < from || range.last >= to || Color.alpha(pill.atom!!.fill) < 255) continue
            val shape = Path().also { layout?.getSelectionPath(range.first, range.last + 1, it) }
            shape.offset(compoundPaddingLeft.toFloat(), extendedPaddingTop.toFloat())
            canvas.drawPath(shape, brush)
        }
        canvas.restore()
    }

    /** Draw again the pills whose picture is in [urls]. Setting a span again makes Android draw its line. */
    internal fun redrawPills(urls: List<String>) {
        val text = text ?: return
        for (pill in text.pills(0, text.length)) {
            if (pill.atom!!.isSymbol || pill.atom.picture !in urls) continue
            text.setSpan(pill, text.getSpanStart(pill), text.getSpanEnd(pill), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
    }

    internal fun setPills(atoms: FieldAtoms?, width: Int, size: Float, density: Float, icons: AtomIcons?) {
        val text = text ?: return
        if (atoms == null && pillsFor == null || BaseInputConnection.getComposingSpanStart(text) >= 0) return
        val limit = (width - compoundPaddingLeft - compoundPaddingRight).coerceAtLeast(1)
        val source = text.toString()
        val wanted = atoms?.let { listOf(source, it, size, typeface, letterSpacing, textLocales, currentTextColor, limit) }
        if (wanted == pillsFor) return
        pillsFor = wanted
        val old = text.pills(0, source.length).associateBy { text.rangeOf(it) }.toMutableMap()
        // The editor gives its colour to its own paint only when it draws.
        val ink = TextPaint(paint).also { it.color = currentTextColor }
        val new = atoms?.tokens(source).orEmpty().mapNotNull { token ->
            val atom = atoms!!.atom(token.look, size, token.name)
            val rtl = if (atom.direction == 0) source.isRtlAt(token.range.first) else atom.direction == 2
            val style = PillStyle(
                atoms, token.look, token.label, token.name, rtl,
                size, typeface, letterSpacing, textLocales, currentTextColor, limit,
            )
            if (old[token.range]?.style == style) old.remove(token.range).let { null }
            else token.range to PillSpan(style, ink, density, atom, icons)
        }
        if (old.isEmpty() && new.isEmpty()) return
        old.values.forEach(text::removeSpan)
        for ((range, pill) in new) text.setSpan(pill, range.first, range.last + 1, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        // The caret can be in text that was no pill until now.
        passPills(selectionStart, selectionEnd)
        // A keyboard remembers the words around the caret.
        if (isFocused) context.getSystemService(InputMethodManager::class.java)?.restartInput(this)
    }
}

/** Whether the line that holds [at] reads from the right. */
private fun String.isRtlAt(at: Int): Boolean {
    val start = lastIndexOf('\n', at) + 1
    val end = indexOf('\n', at).takeIf { it >= 0 } ?: length
    return TextDirectionHeuristics.FIRSTSTRONG_LTR.isRtl(this, start, end - start)
}

/** Find the pills of the text in the editor. A composition keeps those that it has. */
internal fun ExactFieldHost.syncPills(binding: ExactFieldHost.FieldBinding) {
    val node = scene.nodes[binding.id]?.takeIf { it.generation == binding.generation } ?: return
    val density = binding.view.resources.displayMetrics.density
    val icons = canvasView?.let { AtomIcons(it.images, it.symbols) }
    binding.view.setPills(node.fieldAtoms, (node.width * density).toInt(), node.fieldFontSize, density, icons)
}

internal fun ExactFieldHost.redrawPills(urls: List<String>) = bindings.values.forEach { it.view.redrawPills(urls) }
