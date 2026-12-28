@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.graphics.Canvas
import android.os.Bundle
import android.view.MotionEvent
import android.view.accessibility.AccessibilityNodeInfo

internal const val TEXT_SELECTION = false
internal typealias SelectionOwner = SliderOwner

internal val SceneState.selectionScrolls get() = false
internal val SceneState.isSelecting get() = false
internal fun SceneState.selectable(node: SceneNode) = false
internal fun CanvasHitResult.selectsText(scene: SceneState) = false
internal fun SceneState.holdText(canvas: ExactCanvasView, hit: CanvasHitResult, event: MotionEvent) {}
internal fun SceneState.touchSelection(canvas: ExactCanvasView, event: MotionEvent) = false
internal fun SceneState.leaveSelection(canvas: ExactCanvasView, x: Float, y: Float) = true
internal fun SceneState.keepSelection(canvas: ExactCanvasView) {}
internal fun SceneState.endSelection(canvas: ExactCanvasView) = false
internal fun SceneState.drawHighlight(canvas: ExactCanvasView, target: Canvas, node: SceneNode, shaped: Boolean) {}
internal fun SceneState.highlights(canvas: ExactCanvasView, node: SceneNode) = false
internal fun SceneState.drawHandles(canvas: ExactCanvasView, target: Canvas) {}
internal fun SceneState.describeSelection(info: AccessibilityNodeInfo, node: SceneNode) {}
internal fun SceneState.selectByAction(canvas: ExactCanvasView, node: SceneNode, action: Int, arguments: Bundle?) = false
