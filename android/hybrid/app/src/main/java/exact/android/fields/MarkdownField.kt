package exact.android

import android.graphics.Typeface
import android.os.Handler
import android.os.Looper
import android.text.Editable
import android.text.InputFilter
import android.text.NoCopySpan
import android.text.Spanned
import android.text.TextPaint
import android.text.style.MetricAffectingSpan
import android.util.Log
import android.view.inputmethod.BaseInputConnection
import java.nio.ByteBuffer

internal const val MARKDOWN_FIELD = true

private const val MARKDOWN_BIT = 1 shl 24

// The bits of a look (`src/fields/markdown.rs`). The level of a heading stands above them.
private const val BOLD = 1
private const val ITALIC = 2
private const val CODE = 4
private const val STRIKE = 8
private const val LINK = 16
private const val MARKER = 64
private const val QUOTE = 128
private const val HEADING_SHIFT = 8

internal object MarkdownNative {
    @JvmStatic external fun style(source: String): IntArray?
    @JvmStatic external fun format(source: String, start: Int, end: Int, words: String): Array<String>?
}

/** The shared engine. A test without the native library answers in its place. */
internal open class MarkdownEngine {
    open fun style(source: String): IntArray? = MarkdownNative.style(source)
    open fun format(source: String, start: Int, end: Int, words: String): Array<String>? =
        MarkdownNative.format(source, start, end, words)
}

internal open class MarkdownHost : DisclosureHost() {
    var markdown = MarkdownEngine()

    /** A `format` that waits for the keyboard's batch of edits to end, and the field commands after it. */
    val waiting = ArrayDeque<() -> Unit>()

    /** Whether the first of [waiting] still waits for a batch. */
    var isPaused = false
}

internal open class MarkdownBinding {
    /** The editor's buffer and the source that its spans were made for. */
    var styledText: Editable? = null
    var styledSource: String? = null

    /** Runs once when the keyboard's batch of edits ends or the field goes away. */
    var afterBatch: (() -> Unit)? = null
}

internal data class MarkdownRow(val start: Int, val end: Int, val look: Int) {
    /** A heading or a quote. What a keyboard composes at its end belongs to it. */
    val block get() = look >= QUOTE
}

internal fun markdownRows(words: IntArray): List<MarkdownRow> =
    List(words.size / 3) { MarkdownRow(words[3 * it], words[3 * it + 1], words[3 * it + 2]) }

/**
 * The places in [held] of the rows to remove, and the rows to add. Text that the keyboard still composes
 * keeps what it has.
 */
internal fun restyle(
    held: List<MarkdownRow>, wanted: List<MarkdownRow>, composing: IntRange?,
): Pair<List<Int>, List<MarkdownRow>> {
    fun free(row: MarkdownRow) = composing == null || row.end <= composing.first || row.start > composing.last
    val missing = wanted.toHashSet()
    val stale = held.indices.filter { !missing.remove(held[it]) && free(held[it]) }
    return stale to wanted.filter { it in missing && free(it) }
}

/**
 * Draws a range of the source relative to the field's own font and ink, so a new font size or colour needs no
 * new span. It is not a `ParcelableSpan`, so the clipboard and the keyboard receive the text alone.
 */
internal class MarkdownSpan(val look: Int) : MetricAffectingSpan(), NoCopySpan {
    override fun updateMeasureState(paint: TextPaint) {
        val level = look shr HEADING_SHIFT
        if (level > 0) paint.textSize *= maxOf(1f, 1.7f - 0.15f * level)
        val bold = if (level > 0 || look and BOLD != 0) Typeface.BOLD else 0
        val italic = if (look and ITALIC != 0) Typeface.ITALIC else 0
        val code = look and CODE != 0
        if (bold or italic == 0 && !code) return
        val style = (paint.typeface?.style ?: 0) or bold or italic
        val face = Typeface.create(if (code) Typeface.MONOSPACE else paint.typeface, style)
        // A family without the style is slanted or thickened, as `StyleSpan` does.
        val lacks = style and face.style.inv()
        if (lacks and Typeface.BOLD != 0) paint.isFakeBoldText = true
        if (lacks and Typeface.ITALIC != 0) paint.textSkewX = -0.25f
        paint.typeface = face
    }

    override fun updateDrawState(paint: TextPaint) {
        updateMeasureState(paint)
        if (look and STRIKE != 0) paint.isStrikeThruText = true
        if (look and LINK != 0) paint.isUnderlineText = true
        if (look and (MARKER or QUOTE) != 0) {
            val ink = paint.color
            paint.color = ink and 0xFFFFFF or ((ink ushr 24) * 3 / 5 shl 24)
        }
    }
}

private val ExactFieldHost.FieldBinding.showsMarkdown
    get() = isMultiline && fieldHints and MARKDOWN_BIT != 0

/** Draw the Markdown of the text in the editor. Only the spans that differ change, so only their lines reflow. */
internal fun ExactFieldHost.syncMarkdown(binding: ExactFieldHost.FieldBinding) {
    val shows = binding.showsMarkdown
    if (!shows && binding.styledText == null) return
    val text = binding.view.text ?: return
    if (binding.view.inImeBatchEdit) return
    val source = if (shows) text.toString() else ""
    if (binding.styledText === text && binding.styledSource == source) return
    val spans = text.getSpans(0, text.length, MarkdownSpan::class.java)
    val held = spans.map { MarkdownRow(text.getSpanStart(it), text.getSpanEnd(it), it.look) }
    val wanted = if (source.isEmpty()) emptyList() else markdownRows(markdown.style(source) ?: return)
    val from = BaseInputConnection.getComposingSpanStart(text)
    val to = BaseInputConnection.getComposingSpanEnd(text)
    val composing = (minOf(from, to) until maxOf(from, to)).takeIf { from >= 0 && !it.isEmpty() }
    val (stale, missing) = restyle(held, wanted, composing)
    stale.forEach { text.removeSpan(spans[it]) }
    for (row in missing) {
        val flags = if (row.block) Spanned.SPAN_EXCLUSIVE_INCLUSIVE else Spanned.SPAN_EXCLUSIVE_EXCLUSIVE
        text.setSpan(MarkdownSpan(row.look), row.start, row.end, flags)
    }
    // A plain field is done once its spans are gone.
    binding.styledText = text.takeIf { shows || composing != null }
    // The end of a composition changes no text, and the composed text then needs its styles.
    binding.styledSource = source.takeIf { composing == null }
}

/** Read past the texts of the `format` rows, which stand after the last row in the same order. */
internal fun ByteBuffer.skipFormats(rows: ByteBuffer) {
    var text = rows.limit()
    for (row in 0 until rows.limit() step 24) {
        if (rows.getInt(row + 4) != 7) continue
        check(rows.getInt(row + 8) == text && rows.getInt(row + 12) in 1..rows.capacity() - text) { "invalid EXRV text" }
        text += rows.getInt(row + 12)
    }
    position(position() + text - rows.limit())
}

/** The command of a `format` row and its argument, with a line feed between them. */
internal fun ByteBuffer.formatWords(row: Int): String {
    val words = ByteArray(getInt(row + 12))
    val all = duplicate()
    all.limit(all.capacity())
    all.position(getInt(row + 8))
    all.get(words)
    return String(words, Charsets.UTF_8)
}

/** Run a command for the element [id], after a `format` that still waits for the keyboard. */
internal fun ExactFieldHost?.inOrder(id: Int, command: () -> Unit) {
    if (this == null || waiting.isEmpty()) command() else waiting += whileLive(id, command)
}

/** [command], unless the element [id] goes away or is replaced before it runs. */
private fun ExactFieldHost.whileLive(id: Int, command: () -> Unit): () -> Unit {
    val generation = scene.nodes[id]?.generation
    return { if (scene.nodes[id]?.generation == generation) command() }
}

internal fun ExactFieldHost.FieldBinding.batchEnded() {
    val run = afterBatch ?: return
    afterBatch = null
    run()
}

internal fun ExactFieldHost.dropCommands() = waiting.clear()

private fun ExactFieldHost.runWaiting() {
    isPaused = false
    while (!isPaused && waiting.isNotEmpty()) waiting.removeFirst()()
}

/** Edit the Markdown source around the selection in one step of Undo, as a toolbar does. */
internal fun ExactFieldHost.formatField(id: Int, words: String) {
    val why = format(id, words) ?: return
    Log.w("Exact", "`format` with `${words.substringBefore('\n')}` changes nothing. $why")
}

private fun ExactFieldHost.format(id: Int, words: String): String? {
    val node = scene.nodes[id]
    val binding = bindings[id]?.takeIf { it.generation == node?.generation && it.showsMarkdown }
    if (binding == null || node == null || !isSurfaceActive() || node.inert || node.isCovered ||
        node.isDisabled || node.isReadonlyField
    ) return "No Markdown field with this id is open for editing."
    val edit = binding.view
    if (edit.inImeBatchEdit) {
        isPaused = true
        waiting.addFirst(whileLive(id) { formatField(id, words) })
        // A batch can end inside a change of focus, where a command must not move the focus again.
        binding.afterBatch = { Handler(Looper.getMainLooper()).post { runWaiting() } }
        return null
    }
    // A block moves only in the editor that already has the focus.
    if (!edit.isFocused && !words.startsWith("moveBlock")) applyFieldCommand(id, blur = false)
    if (!edit.isFocused) return "The field does not have the focus."
    binding.endComposition()
    val text = edit.text ?: return null
    val from = edit.selectionStart.coerceAtLeast(0)
    val to = edit.selectionEnd.coerceAtLeast(0)
    val (ranges, value, said) = markdown.format(text.toString(), minOf(from, to), maxOf(from, to), words) ?: return null
    if (ranges.isEmpty()) return "It does not apply to this text or selection."
    val (start, end, first, last) = ranges.split(' ').map(String::toInt)
    // Text cut to `maxlength` could leave half a marker.
    val limit = (edit.filters.lastOrNull() as? InputFilter.LengthFilter)?.max ?: Int.MAX_VALUE
    if (text.length - (end - start) + value.length > limit) return "The result is longer than the field's `maxlength`."
    // One replacement outside a batch is one step for the platform's Undo.
    text.replace(start, end, value)
    if (from > to) edit.restoreSelection(last, first) else edit.restoreSelection(first, last)
    if (said.isNotEmpty()) edit.announceForAccessibility(said)
    return null
}
