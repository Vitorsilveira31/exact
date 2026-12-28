package exact.android

import android.graphics.Path
import android.graphics.RectF
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64

internal const val BOUND_SHAPES = true

/** What one part of an `svg` binds of its shape, as the `EXVC` tail carries it. */
internal class BoundShapes(
    val radius: Float,
    val strokeWidth: Float,
    val strokeOpacity: Float,
    val wire: ByteArray,
) {
    var path: Path? = null
}

internal fun readBoundShapes(buf: ByteBuffer): BoundShapes {
    check(buf.remaining() >= 16) { "truncated EXVC shape values" }
    val radius = buf.float
    val width = buf.float
    val opacity = buf.float
    val length = buf.int
    check(length >= 0 && length <= buf.remaining()) {
        "truncated EXVC outline: length=$length remaining=${buf.remaining()}"
    }
    return BoundShapes(radius, width, opacity, ByteArray(length).also(buf::get))
}

internal fun BoundShapes?.width(): Float =
    if (this != null && strokeWidth in 0f..MAX_STROKE_WIDTH) strokeWidth else 0f

internal fun BoundShapes?.opacity(): Float =
    if (this != null && strokeOpacity.isFinite()) strokeOpacity.coerceIn(0f, 1f) else 0f

/** The outline to draw in place of [baked], which gives a circle its centre and any shape its fill rule. */
internal fun BoundShapes?.outline(baked: Path, circle: Boolean, decode: (ByteBuffer) -> Path): Path {
    val shape = this ?: return NO_OUTLINE
    shape.path?.let { return it }
    val path = if (circle) shape.circle(baked) else shape.decoded(decode)
    path.fillType = baked.fillType
    shape.path = path
    return path
}

private fun BoundShapes.circle(unit: Path): Path {
    val path = Path()
    val box = RectF()
    @Suppress("DEPRECATION")
    unit.computeBounds(box, true)
    val x = box.centerX()
    val y = box.centerY()
    if (radius > 0f && maxOf(Math.abs(x), Math.abs(y)) + radius <= MAX_COORDINATE) {
        path.addCircle(x, y, radius, Path.Direction.CW)
    }
    return path
}

private fun BoundShapes.decoded(decode: (ByteBuffer) -> Path): Path {
    if (wire.isEmpty()) return Path()
    return try {
        val record = ByteBuffer.wrap(Base64.getDecoder().decode(wire)).order(ByteOrder.LITTLE_ENDIAN)
        decode(record).also { check(!record.hasRemaining()) }
    } catch (_: RuntimeException) {
        Path()
    }
}

private val NO_OUTLINE = Path()

// The runtime limits of `vector/src/record.rs`.
private const val MAX_STROKE_WIDTH = 64f
private const val MAX_COORDINATE = 100_000f
