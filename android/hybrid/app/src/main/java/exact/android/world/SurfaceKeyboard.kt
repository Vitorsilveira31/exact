package exact.android

import android.content.Context
import android.text.InputType
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager
import android.view.inputmethod.SurroundingText
import android.view.inputmethod.TextAttribute
import dev.exact.shell.ExactAppSurface
import dev.exact.shell.ExactSurfaceText
import kotlin.math.hypot

internal const val SURFACE_KEYBOARD = true

/** The page has Android's focus. Only its last tapped canvas can own the connection. */
abstract class SurfaceKeyboard(context: Context) : KeyCanvas(context) {
    private val page get() = this as ExactCanvasView
    private val ime get() = context.getSystemService(InputMethodManager::class.java)
    private var editor: ExactAppSurface? = null
    private var connection: Connection? = null
    private var reveal: FieldFocus? = null
    private var pendingHide = false
    private var downX = 0f
    private var downY = 0f

    internal fun surfaceTouch(event: MotionEvent, surface: ExactAppSurface, row: ShownSurface) {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                downX = event.x
                downY = event.y
            }
            MotionEvent.ACTION_POINTER_DOWN -> downX = Float.NaN
            MotionEvent.ACTION_MOVE, MotionEvent.ACTION_UP -> {
                for (i in 0 until event.historySize) {
                    if (hypot(event.getHistoricalX(0, i) - downX, event.getHistoricalY(0, i) - downY) > page.touchSlop)
                        downX = Float.NaN
                }
                if (hypot(event.x - downX, event.y - downY) > page.touchSlop) downX = Float.NaN
                if (event.actionMasked == MotionEvent.ACTION_UP && downX.isFinite() && isFocused) {
                    if (KEY_SURFACES && page.keysNode(false) != 0) page.commandKeys(0, true)
                    syncEditor(surface, row, true)
                }
            }
        }
    }

    internal fun syncEditor(surface: ExactAppSurface, row: ShownSurface, tap: Boolean = false) {
        if (!tap && surface !== editor) return
        val node = page.scene.nodes[row.node]
        if (node == null || node.generation != row.generation || node.width <= 0f || node.height <= 0f ||
            node.flags and OPENS_KEYBOARD == 0)
            return leaveEditor(surface)
        val changed = editor !== surface
        if (changed) {
            pendingHide = false
            editor = surface
            reveal = FieldFocus(row.node, row.generation)
        }
        if (tap) {
            // Android can replace the keyboard while the page keeps the focus.
            if (changed || connection?.composing != true) {
                connection?.retire()
                ime?.restartInput(this)
            }
            post {
                if (editor === surface && isFocused && hasWindowFocus()) ime?.showSoftInput(this, 0)
            }
        }
        reveal?.let { page.revealField(it) }
    }

    internal fun blurSurface(id: Int) {
        for (view in page.surfaces) view.input.blur(id)
        finishSurfacePress()
    }

    internal fun leaveEditor(surface: ExactAppSurface, pressing: Boolean = false) {
        if (surface !== editor) return
        connection?.retire()
        editor = null
        reveal = null
        // A press can move to another editor in the same view. Retire the old connection
        // now, but wait for the tap or cancellation before telling Android to disconnect.
        pendingHide = true
        if (!pressing) finishSurfacePress()
    }

    internal fun finishSurfacePress() {
        if (!pendingHide) return
        pendingHide = false
        ime?.restartInput(this)
        post {
            if (editor == null && rootView.findFocus()?.onCheckIsTextEditor() != true)
                ime?.hideSoftInputFromWindow(windowToken, 0)
        }
    }

    override fun onCheckIsTextEditor() = editor != null || super.onCheckIsTextEditor()

    override fun onCreateInputConnection(info: EditorInfo): InputConnection? {
        val target = editor ?: return super.onCreateInputConnection(info)
        connection?.retire()
        info.inputType = InputType.TYPE_CLASS_TEXT
        info.imeOptions = EditorInfo.IME_ACTION_NONE or EditorInfo.IME_FLAG_NO_FULLSCREEN or
            EditorInfo.IME_FLAG_NO_EXTRACT_UI or EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING
        info.initialSelStart = 0
        info.initialSelEnd = 0
        return Connection(target).also { connection = it }
    }

    /** Only the uncommitted text belongs to Android. The drawer owns the document and its cursor. */
    private inner class Connection(val target: ExactAppSurface) : BaseInputConnection(this@SurfaceKeyboard, true) {
        private var draft = ""
        private var anchor = 0
        private var cursor = 0
        private var from = -1
        private var to = -1
        private val current get() = connection === this
        val composing get() = draft.isNotEmpty()

        fun retire() {
            if (!current) return
            if (draft.isNotEmpty()) ExactSurfaceText.text(target, "", -1, -1)
            draft = ""
            anchor = 0
            cursor = 0
            from = -1
            to = -1
            connection = null
        }

        override fun closeConnection() {
            retire()
            super.closeConnection()
        }

        private val low get() = minOf(anchor, cursor)
        private val high get() = maxOf(anchor, cursor)
        private val replaceStart get() = if (from >= 0) from else low
        private val replaceEnd get() = if (to >= 0) to else high

        override fun getSelectedText(flags: Int) =
            if (anchor == cursor) null else draft.substring(low, high)

        override fun getSurroundingText(before: Int, after: Int, flags: Int): SurroundingText {
            val start = low - before.coerceIn(0, low)
            val end = high + after.coerceIn(0, draft.length - high)
            return SurroundingText(draft.substring(start, end), anchor - start, cursor - start, start)
        }

        override fun getTextBeforeCursor(length: Int, flags: Int) =
            draft.substring(low - length.coerceIn(0, low), low)

        override fun getTextAfterCursor(length: Int, flags: Int) =
            draft.substring(high, high + length.coerceIn(0, draft.length - high))

        private fun splitsPair(at: Int) = at in 1 until draft.length &&
            draft[at - 1].isHighSurrogate() && draft[at].isLowSurrogate()

        private fun boundary(at: Int) = if (splitsPair(at)) at - 1 else at.coerceIn(0, draft.length)

        override fun setSelection(start: Int, end: Int): Boolean {
            if (!current || start !in 0..draft.length || end !in 0..draft.length) return false
            anchor = boundary(start)
            cursor = boundary(end)
            ime?.updateSelection(page, anchor, cursor, from, to)
            return true
        }

        private fun mark(text: String, start: Int, end: Int): Boolean {
            if (!current || !ExactSurfaceText.text(target, text, start, end)) return false
            draft = if (start < 0) "" else text
            // An empty mark leaves the rest of the draft available for selection.
            from = if (start == end) -1 else start
            to = if (start == end) -1 else end
            return true
        }

        override fun setComposingRegion(start: Int, end: Int): Boolean {
            val low = boundary(minOf(start, end))
            val high = boundary(maxOf(start, end))
            if (low == high) return finishComposingText()
            return mark(draft, low, high) && setSelection(anchor, cursor)
        }

        override fun setComposingText(text: CharSequence, position: Int): Boolean {
            val start = replaceStart
            val next = draft.replaceRange(start, replaceEnd, text)
            val end = start + text.length
            if (next.isEmpty()) return commitText("", 1)
            val at = if (position > 0) end.toLong() + position - 1 else start.toLong() + position
            val caret = at.coerceIn(0, next.length.toLong()).toInt()
            return mark(next, start, end) && setSelection(caret, caret)
        }

        override fun commitText(text: CharSequence, position: Int) =
            commitRange(replaceStart, replaceEnd, text)

        override fun replaceText(start: Int, end: Int, text: CharSequence, position: Int, attr: TextAttribute?): Boolean {
            if (start < 0 || end < 0) return false
            return commitRange(boundary(minOf(start, end)), boundary(maxOf(start, end)), text)
        }

        private fun commitRange(start: Int, end: Int, text: CharSequence): Boolean {
            val next = draft.replaceRange(start, end, text)
            return mark(next, -1, -1) && setSelection(0, 0)
        }

        override fun finishComposingText() =
            current && (draft.isEmpty() || mark(draft, -1, -1) && setSelection(0, 0))

        override fun deleteSurroundingText(before: Int, after: Int) = delete(before, after, false)

        override fun deleteSurroundingTextInCodePoints(before: Int, after: Int) = delete(before, after, true)

        private fun delete(before: Int, after: Int, points: Boolean): Boolean {
            if (!current || before < 0 || after < 0) return false
            val left = minOf(before, if (points) draft.codePointCount(0, low) else low)
            val right = minOf(after, if (points) draft.codePointCount(high, draft.length) else draft.length - high)
            if (left != 0 || right != 0) {
                var start = if (points) draft.offsetByCodePoints(low, -left) else low - left
                var end = if (points) draft.offsetByCodePoints(high, right) else high + right
                // A UTF-16 deletion can stop between the two halves of a supplementary character.
                if (start < low && splitsPair(start)) start--
                if (end > high && splitsPair(end)) end++
                if (!erase(start, low, high, end)) return false
            }
            return before == left && after == right ||
                ExactSurfaceText.delete(target, before - left, after - right, points)
        }

        // Surrounding deletion preserves the selection. A Delete key removes the selection itself.
        private fun erase(start: Int, keepStart: Int, keepEnd: Int, end: Int): Boolean {
            val next = draft.removeRange(keepEnd, end).removeRange(start, keepStart)
            fun shift(at: Int) = at - (at - start).coerceIn(0, keepStart - start) -
                (at - keepEnd).coerceIn(0, end - keepEnd)
            val a = shift(anchor)
            val b = shift(cursor)
            val first = if (from < 0) start else shift(from)
            val last = if (to < 0) start else shift(to)
            val sent = if (next.isEmpty()) mark("", -1, -1) else mark(next, first, last)
            return sent && setSelection(a, b)
        }

        override fun performEditorAction(action: Int) = finishComposingText() && commitText("\n", 1)

        override fun sendKeyEvent(event: KeyEvent): Boolean {
            if (!current) return false
            val up = event.action == KeyEvent.ACTION_UP
            return when (event.keyCode) {
                KeyEvent.KEYCODE_DEL, KeyEvent.KEYCODE_FORWARD_DEL -> when {
                    up -> true
                    anchor != cursor -> erase(low, high, high, high)
                    event.keyCode == KeyEvent.KEYCODE_DEL -> deleteSurroundingTextInCodePoints(1, 0)
                    else -> deleteSurroundingTextInCodePoints(0, 1)
                }
                KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER -> up || performEditorAction(0)
                else -> super.sendKeyEvent(event)
            }
        }
    }

    private companion object {
        const val OPENS_KEYBOARD = 1 shl 8
    }
}
