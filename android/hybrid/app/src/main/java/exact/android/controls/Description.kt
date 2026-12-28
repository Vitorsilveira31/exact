package exact.android

import android.view.View
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import java.nio.ByteBuffer

internal const val DESCRIPTIONS = true

private const val TAG = 0x2c

open class DescribedNode : DecoratedNode() {
    /** The text of `aria-description`, or of the elements that `aria-describedby` names. */
    internal var description = ""

    /** The description that the view of a field last gave notice of, after its language. */
    internal var toldDescription = ""
}

internal fun SceneState.readDescription(node: SceneNode, buf: ByteBuffer) {
    node.description = ""
    if (buf.get(buf.position()).toInt() != TAG) return
    buf.get()
    node.description = readUtf8(buf)
}

internal fun SceneNode.forgetDescription() {
    description = ""
    toldDescription = ""
}

/**
 * The tooltip is a text of its own beside the name, the state and the hint. The hint of a field is
 * its placeholder.
 */
internal fun SceneNode.describe(info: AccessibilityNodeInfo) {
    if (description.isNotEmpty()) info.tooltipText = if (TEXT_LANGUAGE) spoken(description) else description
}

/** A field is a view of its own, so the event of the canvas does not make a screen reader ask it again. */
internal fun SceneNode.tellDescription(field: View) {
    val now = if (TEXT_LANGUAGE && description.isNotEmpty()) "$language\n$description" else description
    if (toldDescription == now) return
    toldDescription = now
    field.sendAccessibilityEvent(AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED)
}
