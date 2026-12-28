package exact.android

import android.graphics.Path
import java.nio.ByteBuffer

internal const val BOUND_SHAPES = false
internal typealias BoundShapes = Any

internal fun readBoundShapes(@Suppress("UNUSED_PARAMETER") buf: ByteBuffer): BoundShapes? = null
internal fun BoundShapes?.width(): Float = 0f
internal fun BoundShapes?.opacity(): Float = 0f
internal fun BoundShapes?.outline(
    baked: Path,
    @Suppress("UNUSED_PARAMETER") circle: Boolean,
    @Suppress("UNUSED_PARAMETER") decode: (ByteBuffer) -> Path,
): Path = baked
