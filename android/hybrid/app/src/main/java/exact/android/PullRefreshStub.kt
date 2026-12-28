@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.graphics.Canvas
import android.view.accessibility.AccessibilityNodeInfo

internal const val PULL_REFRESH = false
internal const val FLAG_REFRESH = 0
typealias PullRefreshHost = SelectHost
internal fun SceneState.canPull(node: SceneNode) = false

internal fun SceneState.pullTarget(hit: CanvasHitResult, dx: Float, dy: Float): SceneNode? = null
internal fun SceneState.beginPull(
    hit: CanvasHitResult?, lock: ExactCanvasView.ScrollAxisLock, dx: Float, dy: Float, fingers: Int,
) = lock
internal fun SceneState.pull(node: SceneNode, by: Float) = by
internal fun SceneState.releasePull(canvas: ExactCanvasView) = false
internal fun SceneState.cancelPull(canvas: ExactCanvasView) {}
internal fun SceneState.refreshSettlement(canvas: ExactCanvasView, id: Int, wireKind: Int): (() -> Unit)? = null
internal fun SceneState.showRefreshing() {}
internal fun SceneState.drawRefresh(view: ExactCanvasView, canvas: Canvas, node: SceneNode, w: Float, h: Float) = false
internal fun SceneState.offerRefresh(info: AccessibilityNodeInfo, node: SceneNode) {}
internal fun SceneState.refreshByAction(canvas: ExactCanvasView, node: SceneNode, action: Int) = false
