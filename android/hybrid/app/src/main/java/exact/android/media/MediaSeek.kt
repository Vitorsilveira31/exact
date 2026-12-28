package exact.android

import java.nio.ByteBuffer

internal const val MEDIA_SEEK = true

/** Reads the optional `EXSK` tail of `android/hybrid/src/seeks.rs`: the moves of `fastSeek`. */
internal inline fun ByteBuffer.readSeeks(move: (node: Int, ms: Int) -> Unit) {
    if (remaining() < 8 || getInt(position()) != 0x4558534B) return
    int
    val count = int
    check(count in 1..remaining() / 8) { "invalid EXSK count $count" }
    repeat(count) { move(int, int) }
}
