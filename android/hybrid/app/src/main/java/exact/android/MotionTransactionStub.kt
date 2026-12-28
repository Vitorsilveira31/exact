@file:Suppress("UNUSED_PARAMETER")

package exact.android

import java.nio.ByteBuffer

/** No action skips the transitions of its update. */
internal const val MOTION_TRANSACTION = false
internal typealias MotionOwner = ShortcutOwner

internal inline val SceneState.still get() = false
internal inline var SceneState.landed: (() -> Unit)?
    get() = null
    set(value) {}

internal inline fun SceneState.readStill(buf: ByteBuffer) {}

internal inline fun CanvasMotion.changes(
    node: SceneNode, last: CanvasMotion?, lastOpacity: Float?, land: (Int, Float, Float, Float, Float) -> Unit,
) {}
