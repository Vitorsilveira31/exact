package exact.android

import android.text.InputFilter
import android.text.InputType
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.view.KeyEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.view.inputmethod.EditorInfo
import android.widget.EditText

private fun isBreak(c: Char) = c == '\n' || c == '\r'

/** HTML drops the line breaks of an `input`'s value, also those that a paste brings. */
private object LineBreaks : InputFilter {
    override fun filter(
        source: CharSequence, start: Int, end: Int, dest: Spanned, dstart: Int, dend: Int,
    ): CharSequence? {
        if ((start until end).none { isBreak(source[it]) }) return null
        val kept = SpannableStringBuilder(source, start, end)
        for (i in kept.length - 1 downTo 0) if (isBreak(kept[i])) kept.delete(i, i + 1)
        return kept
    }
}

/** An `input` that wraps its value (LLP 1245.001 D4). Admission passes content sizing for no other. */
internal val SceneNode.isVerticalInput: Boolean get() = growsWithContent && !isFieldMultiline

/** The value that the field shows. */
internal val SceneNode.fieldText: String
    get() = if (isVerticalInput && text.any(::isBreak)) text.filterNot(::isBreak) else text

internal val EditText.isVertical: Boolean get() = LineBreaks in filters

internal fun EditText.syncVertical(vertical: Boolean) {
    if (vertical == isVertical) return
    filters = if (vertical) arrayOf(LineBreaks, *filters) else filters.filter { it !== LineBreaks }.toTypedArray()
}

/** Android gives an editor with several lines a Return key. This one keeps the action of its `enterkeyhint`. */
internal fun EditText.offerAction(info: EditorInfo) {
    if (!isVertical) return
    info.inputType = info.inputType and InputType.TYPE_TEXT_FLAG_MULTI_LINE.inv()
    info.imeOptions = info.imeOptions and EditorInfo.IME_FLAG_NO_ENTER_ACTION.inv()
}

internal fun EditText.describeInput(info: AccessibilityNodeInfo) {
    if (!isVertical) return
    info.isMultiLine = false
    info.inputType = info.inputType and InputType.TYPE_TEXT_FLAG_MULTI_LINE.inv()
}

/**
 * TextView submits or moves on for this flag, with or without a modifier, and types no line.
 * Before API 30 it does so for the main Return key only.
 */
internal fun EditText.returnKey(event: KeyEvent): KeyEvent = if (!isVertical || !event.isEnter) event else KeyEvent(
    event.downTime, event.eventTime, event.action, KeyEvent.KEYCODE_ENTER, event.repeatCount, 0,
    event.deviceId, event.scanCode, event.flags or KeyEvent.FLAG_EDITOR_ACTION, event.source,
)
