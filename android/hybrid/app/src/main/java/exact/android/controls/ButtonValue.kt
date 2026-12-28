package exact.android

import android.os.Build
import android.view.accessibility.AccessibilityNodeInfo

internal const val BUTTON_VALUES = true

/** Where AndroidX reads the state description before API 30. */
private const val STATE_DESCRIPTION =
    "androidx.view.accessibility.AccessibilityNodeInfoCompat.STATE_DESCRIPTION_KEY"

/**
 * `-exact-accessibility-value` arrives where a field has its placeholder. U+0001 tells it from the
 * placeholder of a date input, which is a button too.
 */
private const val VALUE = '\u0001'

internal fun SceneNode.changesButtonValue(from: String): Boolean =
    placeholder != from && (placeholder.startsWith(VALUE) || from.startsWith(VALUE))

/** TalkBack reads the state after the name, and again when it changes under its cursor. */
internal fun SceneNode.describeButtonValue(info: AccessibilityNodeInfo) {
    if (!placeholder.startsWith(VALUE)) return
    val value = placeholder.substring(1)
    if (Build.VERSION.SDK_INT >= 30) info.stateDescription = value else info.extras.putCharSequence(STATE_DESCRIPTION, value)
}
