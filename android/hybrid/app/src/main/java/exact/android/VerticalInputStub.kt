@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")

package exact.android

import android.view.KeyEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.view.inputmethod.EditorInfo
import android.widget.EditText

internal inline val SceneNode.isVerticalInput: Boolean get() = false
internal inline val SceneNode.fieldText: String get() = text
internal inline val EditText.isVertical: Boolean get() = false

internal inline fun EditText.syncVertical(vertical: Boolean) {}
internal inline fun EditText.offerAction(info: EditorInfo) {}
internal inline fun EditText.describeInput(info: AccessibilityNodeInfo) {}
internal inline fun EditText.returnKey(event: KeyEvent): KeyEvent = event
