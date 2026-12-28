@file:Suppress("UNUSED_PARAMETER")
package exact.android

// SWIPE_ROWS guards each call.
internal const val SWIPE_ROWS = false
internal typealias SwipeRows = Unit

internal fun swipeRows(view: ExactCanvasView, scene: SceneState) = Unit
internal val SwipeRows.rowCloses get() = false
internal fun SwipeRows.rowMoves(node: SceneNode) {}
internal fun SwipeRows.rowsWritten() {}
internal fun SwipeRows.rowLift(dx: Float, dy: Float) {}
internal fun SwipeRows.closeRows(except: Int = 0) {}
internal fun SwipeRows.finishRows() {}
