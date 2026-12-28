@file:Suppress("UNUSED_PARAMETER")
package exact.android

// SNAP_CHANGES guards each call.
internal const val SNAP_CHANGES = false
internal typealias SnapChanges = Unit

internal fun snapChanges(scene: SceneState, report: (Int, Int, String) -> Unit) = Unit
internal val SnapChanges.owes get() = false
internal fun SnapChanges.noteStarts() {}
internal fun SnapChanges.moved(node: SceneNode) {}
internal fun SnapChanges.rested(only: Int = 0) {}
