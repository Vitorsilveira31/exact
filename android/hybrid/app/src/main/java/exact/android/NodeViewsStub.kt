@file:Suppress("UNUSED_PARAMETER", "UnusedReceiverParameter")

package exact.android

import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeProvider

// NODE_VIEWS guards each call.
internal const val NODE_VIEWS = false
internal typealias NodeViewLayout = StopLayout
internal typealias NodeViewProvider = AccessibilityNodeProvider

internal val CanvasAccessibility.nodeViews get() = HashMap<Int, View>()
internal val ExactCanvasView.nodeViews get() = HashMap<Int, View>()
internal fun HashMap<Int, View>.place(id: Int, parent: Int) {}
internal fun HashMap<Int, View>.with(exposed: Set<Int>) = exposed
internal fun HashMap<Int, View>.join(id: Int, view: View, info: AccessibilityNodeInfo) {}
