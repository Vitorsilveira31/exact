package exact.android

import android.os.Build
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction

internal const val SPINBUTTONS = true

private const val FLAG_FIELD_KEY = 1 shl 14

/** Where AndroidX reads the state description before API 30. */
private const val STATE_DESCRIPTION =
    "androidx.view.accessibility.AccessibilityNodeInfoCompat.STATE_DESCRIPTION_KEY"

/** A spinbutton that the app draws itself: its `keydown` action changes the value (LLP 1172.001 E9). */
internal val SceneNode.hearsArrows: Boolean
    get() {
        val heard = FLAG_FIELD_KEY or FLAG_FOCUSABLE
        return kind == KIND_BOX && role == ROLE_SPINBUTTON && flags and (heard or FLAG_PRESSABLE) == heard
    }

/** The spinbutton that holds a node, or the node. A screen reader does not enter a spinbutton. */
internal fun SceneState.spinbuttonAround(id: Int): Int {
    var node = nodes[id]
    while (node != null) {
        if (node.hearsArrows) return node.id
        node = nodes[node.parentId]
    }
    return id
}

/**
 * Its value and its two steps. The arrow keys cannot set a given value, so the node offers no
 * `ACTION_SET_PROGRESS`.
 */
internal fun SceneNode.describeSpinbutton(info: AccessibilityNodeInfo) {
    if (!hearsArrows) return
    info.isFocusable = true
    // The text drawn inside repeats the value.
    if (text.isNotEmpty()) {
        info.text = null
        if (Build.VERSION.SDK_INT >= 30) info.stateDescription = text else info.extras.putCharSequence(STATE_DESCRIPTION, text)
    }
    if (isDisabled) return
    info.addAction(AccessibilityAction.ACTION_SCROLL_FORWARD)
    info.addAction(AccessibilityAction.ACTION_SCROLL_BACKWARD)
}

/** Whether the action was a step of a spinbutton that a person can use now. */
internal fun ExactCanvasView.adjustSpinbutton(node: SceneNode, action: Int): Boolean {
    val key = when (action) {
        AccessibilityNodeInfo.ACTION_SCROLL_FORWARD -> "ArrowUp"
        AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD -> "ArrowDown"
        else -> return false
    }
    if (!node.hearsArrows) return false
    commitGesture(node.id, KEY, "$key\n$key\nfalse\nfalse")
    return true
}
