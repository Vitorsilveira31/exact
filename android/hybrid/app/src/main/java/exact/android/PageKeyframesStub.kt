@file:Suppress("UNUSED_PARAMETER", "UnusedReceiverParameter")

package exact.android

import android.graphics.Canvas
import android.graphics.RenderNode
import exact.android.ExactPredictiveBack.StackFrame
import java.nio.ByteBuffer

/** An app whose routes have no `::view-transition-new` or `::view-transition-old` pays for neither. */
internal const val PAGE_KEYFRAMES = false
internal typealias PageKeyframes = Any
internal typealias PageTurn = Any
internal typealias PageParts = Any

internal inline fun SceneState.readPageMotion(buf: ByteBuffer) {}
internal inline fun SceneState.playsBoth(page: SceneEntry, beneath: SceneEntry) = false
internal inline fun SceneState.entersAtOnce(page: SceneNode) = false
internal inline val SceneEntry.leavesAtOnce get() = false
internal inline fun PageKeyframes.keepLeaving(page: SceneEntry, node: SceneNode) = false
internal inline fun PageKeyframes.playEnter(scene: SceneState, page: SceneNode, over: Boolean) {}
internal inline fun PageKeyframes.playLeave() {}
internal inline fun <T> PageKeyframes.holdPage(scene: SceneState, target: T) {}
internal inline fun PageKeyframes.releasePage() {}
internal inline val PageKeyframes.holdsPage get() = false
internal inline val PageKeyframes.playLength: Long? get() = null
internal inline fun PageKeyframes.pageFrame(part: Float, over: Boolean, density: Float): StackFrame? = null
internal inline val StackFrame.plays get() = false
internal inline fun StackFrame.uncovers(
    scene: SceneState,
    id: Int,
    page: Int,
    density: Float,
    transformFor: (Int) -> GestureController.TransformState?,
) = incomingAlpha
internal inline fun Canvas.turnPage(frame: StackFrame) {}
internal inline fun RenderNode.placePage(frame: StackFrame) {}
