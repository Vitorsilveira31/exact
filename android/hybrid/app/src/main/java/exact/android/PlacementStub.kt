@file:Suppress("UNUSED_PARAMETER")
package exact.android

import java.nio.ByteBuffer

internal const val LIST_PLACEMENT = false
typealias PlacementOwner = KeyboardOwner
@Suppress("NOTHING_TO_INLINE")
internal inline fun SceneState.shownScrollY(node: SceneNode) = keyboardMotion.shownScrollY(node, node.scrollY)
internal val SceneState.placements get() = PlacementStub
internal fun SceneState.reportLists(above: List<Int>) {}
internal object PlacementStub {
    fun read(scene: SceneState, buf: ByteBuffer, renewed: IntArray) {}
    fun resetOnDecodeFailure() {}
    fun owns(node: SceneNode) = false
    fun remember(scene: SceneState, node: SceneNode, y: Float, height: Float, retiring: Boolean = false) {}
    fun shownScrollY(scene: SceneState, node: SceneNode, offset: Float) = offset
    fun gestureMinY(node: SceneNode) = 0f
    fun gestureMaxY(node: SceneNode) = node.maxScrollY
    fun commit(scene: SceneState) {}
    fun begin(scene: SceneState, id: Int, gesture: Any) {}
    fun rest(scene: SceneState, id: Int, gesture: Any?) {}
    fun move(scene: SceneState, node: SceneNode, force: Boolean) = false
    fun send(h: Long, now: Long) {}
    val live get() = false
    val resting get() = false
    val sequence: Int? get() = null
    fun quiet(h: Long, outcome: DrainOutcome): FloatArray? = null
    fun delivered(scene: SceneState, report: PlacementStub, quiet: FloatArray? = null) {}
    fun attach(deliver: (PlacementStub) -> Unit, invalidate: (SceneNode) -> Unit) {}
}
internal object PlacementNative {
    fun scale(h: Long, density: Float) {}
}
