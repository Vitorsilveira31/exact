@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.widget.OverScroller
import java.nio.ByteBuffer

internal const val SCROLL_SNAP = false
typealias ScrollSnapHost = ScrollZoomHost

internal fun SceneState.clearSnap() {}
internal fun SceneState.removeSnap(id: Int) {}
internal fun SceneState.holdStops(nodes: Map<Int, SceneNode>, renewed: IntArray) {}
internal fun SceneState.keepStops(nodes: Map<Int, SceneNode>, placed: (SceneNode) -> Boolean, moved: (SceneNode) -> Unit) {}
internal fun SceneState.takeKeptStops(nodes: Map<Int, SceneNode>, shown: (SceneNode) -> Boolean): Map<Int, ScrollOwner>? = null
internal fun SceneState.readSnap(id: Int, geometry: Int, buf: ByteBuffer) {}
internal fun SceneState.cancelSnapSettle(node: SceneNode? = null, x: Boolean = true, y: Boolean = true) {}
internal fun SceneState.beginSnap(node: SceneNode, across: Boolean, scroller: OverScroller, density: Float) {}
internal fun SceneState.beginGlide(scroller: OverScroller, density: Float) {}
internal fun SceneState.endGlide() {}
internal fun SceneState.glideShift(node: SceneNode, start: Float) = 0f
internal val SceneState.unrested: Set<Int> get() = emptySet()
internal typealias SnapSettles = Unit
internal fun snapSettles(view: ExactCanvasView, scene: SceneState) = Unit
internal fun SnapSettles.carry(node: SceneNode?, across: Boolean, fling: OverScroller, gesture: Any?) = false
internal fun SnapSettles.hold(node: SceneNode?, across: Boolean, gesture: Any?) {}
internal fun SnapSettles.hold(hits: CanvasHitResult) {}
internal fun SnapSettles.isHeld(id: Int) = false
internal fun SnapSettles.take(node: SceneNode) {}
internal fun SnapSettles.takeWritten() {}
internal fun SnapSettles.letSettle() {}
internal fun SnapSettles.land() {}
internal fun SceneState.nearestStop(node: SceneNode, across: Boolean, at: Float) = at
internal fun SceneState.snapTarget(node: SceneNode, across: Boolean, projected: Float, speed: Float = 0f) = projected
