package exact.android

import android.content.Context
import android.widget.CheckBox
import android.widget.RadioButton
import android.widget.Switch

internal const val STATE_WORDS = true

/** Whether a node is on or off, also while it is off. */
internal val SceneNode.isTwoState: Boolean get() = TOGGLES && isToggle || isCheckableAccessibilityRole(role)

/**
 * "On" or "not checked" in the phone's language, from the platform's own control. Without it a screen
 * reader says nothing about an empty checkbox.
 */
internal fun SceneNode.stateWords(context: Context): CharSequence? {
    val control = when {
        kind == KIND_SWITCH || role == ROLE_SWITCH -> Switch(context)
        role == ROLE_RADIO || role == ROLE_MENUITEM_RADIO -> RadioButton(context)
        else -> CheckBox(context)
    }
    control.isChecked = isAxChecked
    return control.stateDescription
}
