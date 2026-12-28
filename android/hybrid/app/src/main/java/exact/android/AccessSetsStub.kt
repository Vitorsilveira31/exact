@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.accessibility.AccessibilityNodeInfo
import java.nio.ByteBuffer

internal const val ACCESS_SETS = false
internal typealias AccessSetNode = InterestNode

internal val SceneNode.inAccessSet: Boolean get() = false
internal val SceneNode.isListItem: Boolean get() = false
internal val SceneNode.isNamedByText: Boolean get() = false
internal val SceneNode.isTreeItem: Boolean get() = false
internal fun SceneState.isInPlainList(node: SceneNode): Boolean = false
internal fun SceneState.accessSetClassOf(node: SceneNode): String? = null
internal fun SceneState.readAccessSet(node: SceneNode, buf: ByteBuffer) {}
internal fun SceneNode.forgetAccessSet() {}
internal fun SceneState.describeAccessSet(info: AccessibilityNodeInfo, node: SceneNode) {}
