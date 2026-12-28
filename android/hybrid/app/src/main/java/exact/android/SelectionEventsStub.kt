@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.graphics.Matrix
import android.graphics.RectF

// SELECTION_EVENTS guards each call.
internal const val SELECTION_EVENTS = false
internal typealias SelectionReports = Unit

internal fun selectionReports(canvas: ExactCanvasView) = Unit
internal inline fun SelectionReports.tell(
    scene: SceneState, node: SceneNode, range: IntRange?, toView: Matrix, clip: RectF, lines: () -> Any?,
) {}
