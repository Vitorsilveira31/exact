@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.widget.OverScroller
import java.nio.ByteBuffer

internal const val LIST_REVEALS = false

internal inline fun SceneState.revealRows(
    buf: ByteBuffer,
    fingerDown: Boolean,
    dragId: Int,
    reportDrag: (SceneNode) -> Unit,
    glideId: Int,
    onGlideTarget: (moving: Boolean) -> Unit,
    root: Int = 0,
    noinline follow: ((ticket: Int, look: () -> List<ListStep>?, reveal: () -> Unit) -> Unit)? = null,
    move: (SceneNode, Float, Float, ListLanding?) -> Unit,
) {}

internal fun startListScroll(scroller: OverScroller, node: SceneNode, x: Float, y: Float, density: Float) {}

internal fun SceneState.glideOwner(hit: CanvasHitResult?, id: Int, root: Int): SceneNode? = null
