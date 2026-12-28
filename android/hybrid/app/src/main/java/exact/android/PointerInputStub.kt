@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.MotionEvent
import java.nio.ByteBuffer

// POINTER_EVENTS guards each call.
internal const val POINTER_EVENTS = false
typealias PointerNode = ControlNode
typealias PointerCanvas = ControlCanvas
internal typealias PointerHit = CanvasHitState
internal typealias PointerHold = Unit

internal val SceneNode.takesPointer get() = false
internal fun SceneNode.clearPointer() {}
internal fun SceneNode.readPointer(buf: ByteBuffer) {}
internal val CanvasHitResult.pointerId get() = 0
internal fun CanvasHitResult.meetPointer(node: SceneNode) {}
internal val ExactCanvasView.pointers get() = Unit
internal fun PointerHold.began(id: Int, event: MotionEvent) {}
internal fun PointerHold.follow(event: MotionEvent) {}
internal fun PointerHold.recheck() {}
internal fun PointerHold.takeAway() {}
