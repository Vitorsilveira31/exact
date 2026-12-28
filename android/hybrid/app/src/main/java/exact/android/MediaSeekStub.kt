@file:Suppress("UNUSED_PARAMETER")

package exact.android

import java.nio.ByteBuffer

/** No action moves a player. */
internal const val MEDIA_SEEK = false

internal inline fun ByteBuffer.readSeeks(move: (node: Int, ms: Int) -> Unit) {}
