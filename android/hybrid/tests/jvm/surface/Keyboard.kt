package android.view.inputmethod

import android.view.KeyEvent
import android.view.View

class InputMethodManager {
    var open = false
    var selection = emptyList<Int>()
    var restarts = 0
    fun restartInput(view: View) { restarts++ }
    fun showSoftInput(view: View, flags: Int): Boolean {
        check(view.isFocused && view.onCheckIsTextEditor())
        open = true
        return true
    }
    fun hideSoftInputFromWindow(token: Any, flags: Int): Boolean {
        open = false
        return true
    }
    fun updateSelection(view: View, start: Int, end: Int, from: Int, to: Int) {
        selection = listOf(start, end, from, to)
    }
}

class EditorInfo {
    var inputType = 0
    var imeOptions = 0
    var initialSelStart = -1
    var initialSelEnd = -1
    companion object {
        const val IME_ACTION_NONE = 1
        const val IME_FLAG_NO_FULLSCREEN = 0x2000000
        const val IME_FLAG_NO_EXTRACT_UI = 0x10000000
        const val IME_FLAG_NO_PERSONALIZED_LEARNING = 0x1000000
    }
}

class TextAttribute
class SurroundingText(val text: CharSequence, val selectionStart: Int, val selectionEnd: Int, val offset: Int)

interface InputConnection {
    fun getSelectedText(flags: Int): CharSequence?
    fun getSurroundingText(before: Int, after: Int, flags: Int): SurroundingText?
    fun replaceText(start: Int, end: Int, text: CharSequence, position: Int, attr: TextAttribute?): Boolean
    fun commitText(text: CharSequence, position: Int): Boolean
    fun setComposingText(text: CharSequence, position: Int): Boolean
    fun setComposingRegion(start: Int, end: Int): Boolean
    fun finishComposingText(): Boolean
    fun deleteSurroundingText(before: Int, after: Int): Boolean
    fun deleteSurroundingTextInCodePoints(before: Int, after: Int): Boolean
    fun performEditorAction(action: Int): Boolean
    fun sendKeyEvent(event: KeyEvent): Boolean
    fun getTextBeforeCursor(length: Int, flags: Int): CharSequence
    fun getTextAfterCursor(length: Int, flags: Int): CharSequence
    fun setSelection(start: Int, end: Int): Boolean
    fun closeConnection()
}

abstract class BaseInputConnection(view: View, editor: Boolean) : InputConnection {
    override fun replaceText(start: Int, end: Int, text: CharSequence, position: Int, attr: TextAttribute?) = false
    override fun getSelectedText(flags: Int): CharSequence? = null
    override fun getSurroundingText(before: Int, after: Int, flags: Int): SurroundingText? = null
    override fun sendKeyEvent(event: KeyEvent) = false
    override fun closeConnection() { finishComposingText() }
}
