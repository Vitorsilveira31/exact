@file:Suppress("UNUSED_PARAMETER")

package exact.android

internal const val TEXT_GROUPS = false
internal inline fun SceneState.selectionOwner(text: SceneNode): SceneNode? = null
internal inline fun SceneState.visitGroup(owner: SceneNode, visit: (SceneNode) -> Unit) {}
