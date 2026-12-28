@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.accessibility.AccessibilityNodeInfo

internal const val BUTTON_VALUES = false

internal fun SceneNode.changesButtonValue(from: String): Boolean = false
internal fun SceneNode.describeButtonValue(info: AccessibilityNodeInfo) {}
