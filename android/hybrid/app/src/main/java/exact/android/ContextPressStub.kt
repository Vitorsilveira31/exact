@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.view.MotionEvent
import java.nio.ByteBuffer

internal const val CONTEXT_MENUS = false
typealias ContextNode = PointerNode
internal typealias ContextOwner = SelectionOwner

internal val SceneNode.asksContext get() = false
internal fun SceneNode.clearContext() {}
internal fun SceneNode.readContext(buf: ByteBuffer) {}
internal fun SceneState.contextName(node: SceneNode): String? = null
internal fun SceneState.holdContext(canvas: ExactCanvasView, hit: CanvasHitResult, event: MotionEvent) = false
internal fun SceneState.touchContext(canvas: ExactCanvasView, event: MotionEvent) = false
internal fun SceneState.dropContext(canvas: ExactCanvasView) {}
internal fun ExactCanvasView.askContext(node: SceneNode) = false
