@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.graphics.Canvas
import android.view.MotionEvent

internal const val TEXT_SELECTION = false
internal typealias SelectionOwner = SliderOwner

internal val SceneNode.isSelectable get() = false
internal fun SceneState.holdText(canvas: ExactCanvasView, hit: CanvasHitResult, event: MotionEvent) {}
internal fun SceneState.touchSelection(canvas: ExactCanvasView, event: MotionEvent) = false
internal fun SceneState.leaveSelection(canvas: ExactCanvasView, x: Float, y: Float) = true
internal fun SceneState.keepSelection(canvas: ExactCanvasView) {}
internal fun SceneState.endSelection(canvas: ExactCanvasView) = false
internal fun SceneState.drawHighlight(canvas: ExactCanvasView, target: Canvas, node: SceneNode) {}
internal fun SceneState.drawHandles(canvas: ExactCanvasView, target: Canvas) {}
