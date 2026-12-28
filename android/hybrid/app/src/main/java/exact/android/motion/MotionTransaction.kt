package exact.android

import java.nio.ByteBuffer

internal const val MOTION_TRANSACTION = true

/** `"EXMT"`, on a scene that `motion(transition="none")` made. */
private const val STILL_MAGIC = 0x45584D54

open class MotionOwner : ShortcutOwner() {
    /** The scene that was applied last shows its changes without a transition. */
    internal var still = false

    /** Called when a scene has said whether it is [still]. A later scene can say otherwise before the next draw. */
    internal var landed: (() -> Unit)? = null
}

internal fun SceneState.readStill(buf: ByteBuffer) {
    still = buf.remaining() >= 4 && buf.getInt(buf.position()) == STILL_MAGIC
    if (still) buf.int
    landed?.invoke()
}

/** Each property whose value this update changes. The others keep their running transition. */
internal inline fun CanvasMotion.changes(
    node: SceneNode, last: CanvasMotion?, lastOpacity: Float?, land: (Int, Float, Float, Float, Float) -> Unit,
) {
    if (last == null || last.scale != scale || last.scaleY != scaleY) land(1, scale, scaleY, 0f, 0f)
    if (observesOpacity && lastOpacity != node.opacity) land(3, node.opacity, 0f, 0f, 0f)
    if (observesTranslate && (last == null || last.tx != tx || last.ty != ty || last.txPct != txPct || last.tyPct != tyPct)) {
        land(0, tx, ty, txPct, tyPct)
    }
    if (observesRotate && last?.rotate != rotate) land(2, rotate, 0f, 0f, 0f)
}
