package exact.android

import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputConnectionWrapper
import android.view.inputmethod.TextAttribute

internal const val FIELD_COMPOSITION = true
private const val COMPLETION_BIT = 1 shl 22
private const val START_BIT = 1 shl 23

internal object CompositionNative {
    @JvmStatic external fun report(
        handle: Long, revision: Long, node: Int, generation: Int, start: Boolean,
        value: String, data: String, secure: Boolean, nowMs: Long,
    ): Boolean
}

private const val MARKED_INPUT = 50

internal class FieldCompletion(
    val data: String, val end: FieldEnd, val start: Boolean = false, val marked: Boolean = false,
)

internal open class CompositionHost : FieldSchemeHost() {
    var onCompletion: FieldDispatch<FieldCompletion>? = null
}

internal fun ExactFieldHost.bindCompletions(
    post: (Runnable) -> Boolean, session: () -> Long, now: () -> Long,
    settle: (Long, Long, Int, Int, Boolean, FieldSettlement) -> Unit,
) {
    onCompletion = FieldDispatch { id, rev, gen, completion, secure, onSettled ->
        post(Runnable {
            val h = session()
            val end = completion.end
            if (completion.marked) {
                val kind = if (secure) MARKED_INPUT or (1 shl 8) else MARKED_INPUT
                val accepted = h != 0L && Native.nativeEvent(h, rev, id, gen, kind, end.value, now())
                return@Runnable settle(h, rev, id, gen, accepted, onSettled)
            }
            val ready = h != 0L &&
                (!end.edit || Native.text(h, rev, id, gen, end.value, secure, now()))
            val completed = ready &&
                CompositionNative.report(h, rev, id, gen, completion.start, end.value, completion.data, secure, now()) &&
                (!end.change ||
                    Native.nativeEvent(h, rev, id, gen, changeEvent(secure), end.value, now()))
            val accepted = completed && (!end.submit || Native.submit(h, rev, id, gen, now()))
            settle(h, rev, id, gen, accepted, onSettled)
        })
    }
}

internal open class CompositionBinding : FieldSchemeBinding() {
    var prefix = -1
    var suffix = 0
    var segment: String? = null
    var secureMark = false
    var submitAfterBatch = false
    val hasMark get() = prefix >= 0

    /** The value and the selection that text about to be marked replaces. */
    var before: FieldCompletion? = null
    /** A start that waits for its batch. */
    var start: FieldCompletion? = null
    var started = false

    // The keyboard can move the mark before the length filter trims its earlier edit.
    fun trimComposition(start: Int, end: Int, length: Int) {
        prefix -= (minOf(prefix, end) - start).coerceAtLeast(0)
        suffix -= (end - maxOf(length - suffix, start)).coerceAtLeast(0)
    }

    fun resetComposition() {
        prefix = -1
        segment = null
        secureMark = false
        submitAfterBatch = false
        start = null
        started = false
    }
}

// Connections share the editable. Remember its surrounding text lengths while
// marked, then keep the committed segment through any later edits in the batch.
internal fun ExactFieldHost.FieldBinding.sampleComposition() {
    val replaced = before
    before = null
    if (suppressWatch || fieldHints and (COMPLETION_BIT or START_BIT) == 0) return
    val text = view.text ?: return
    val start = BaseInputConnection.getComposingSpanStart(text)
    val end = BaseInputConnection.getComposingSpanEnd(text)
    if (start >= 0 && end > start) {
        if (!hasMark && fieldHints and START_BIT != 0) {
            // Marking the text that is there replaces nothing.
            this.start = replaced ?: FieldCompletion("", FieldEnd(text.toString()), start = true)
        }
        prefix = start
        suffix = text.length - end
        secureMark = secureMark || isSecure
        segment = null
    } else if (hasMark && segment == null) {
        val last = text.length - suffix
        segment = if (prefix < last) text.substring(prefix, last) else ""
    }
}

/** Read what the keyboard is about to replace with marked text. */
internal fun ExactFieldHost.FieldBinding.beforeComposition() {
    if (hasMark || suppressWatch || fieldHints and START_BIT == 0) return
    val text = view.text ?: return
    val from = minOf(view.selectionStart, view.selectionEnd)
    val to = maxOf(view.selectionStart, view.selectionEnd)
    val data = if (from in 0 until to) text.substring(from, to) else ""
    before = FieldCompletion(data, FieldEnd(text.toString()), start = true)
}

/** Send the start once its batch is over, before the edits in it. */
internal fun ExactFieldHost.startComposition(binding: ExactFieldHost.FieldBinding) {
    val start = binding.start ?: return
    binding.start = null
    val target = scene.nodes[binding.id] ?: return
    if (target.generation != binding.generation || target.inert || target.isDisabled || target.isReadonlyField) return
    val deliver = onCompletion ?: return
    binding.started = true
    binding.pendingTextPosts++
    deliver(binding.id, scene.revision, binding.generation, start, binding.isSecure, binding)
}

/** Send an edit that the keyboard still marks, so that its `InputEvent` has `isComposing`. */
internal fun ExactFieldHost.dispatchMarked(
    binding: ExactFieldHost.FieldBinding, generation: Int, value: String,
): Boolean {
    val deliver = onCompletion ?: return false
    if (BaseInputConnection.getComposingSpanStart(binding.view.text ?: return false) < 0) return false
    val edit = FieldCompletion("", FieldEnd(value, edit = true), marked = true)
    deliver(binding.id, scene.revision, generation, edit, binding.isSecure, binding)
    return true
}

internal fun ExactFieldHost.finishComposition(
    binding: ExactFieldHost.FieldBinding, end: FieldEnd? = null,
): Boolean {
    val data = binding.segment ?: return false
    val secure = binding.isSecure || binding.secureMark
    val started = binding.started
    binding.resetComposition()
    val target = scene.nodes[binding.id] ?: return false
    if (target.generation != binding.generation || binding.fieldHints and COMPLETION_BIT == 0) return false
    // An app that heard the start hears the end, even if it locked the field between them.
    if (!started && (target.inert || target.isDisabled || target.isReadonlyField)) return false
    val deliver = onCompletion ?: return false
    val completion = FieldCompletion(data, end ?: FieldEnd(binding.view.text.toString()))
    binding.pendingTextPosts++
    deliver(binding.id, scene.revision, binding.generation, completion, secure, binding)
    return true
}

// Android forwards these overloads directly to the target, bypassing
// the two-argument overrides even when the IME passes a null attribute.
internal fun InputConnection.observeAttributes(before: () -> Unit, changed: () -> Unit): InputConnection =
    object : InputConnectionWrapper(this, false) {
        override fun commitText(text: CharSequence, position: Int, attr: TextAttribute?) =
            // A line break can be Return, which the target tells apart.
            if (text.toString() == "\n") commitText(text, position)
            else super.commitText(text, position, attr).also { changed() }
        override fun setComposingText(text: CharSequence, position: Int, attr: TextAttribute?): Boolean {
            before()
            return super.setComposingText(text, position, attr).also { changed() }
        }
        override fun setComposingRegion(start: Int, end: Int, attr: TextAttribute?) =
            super.setComposingRegion(start, end, attr).also { changed() }
    }
