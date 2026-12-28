package exact.android

import java.nio.ByteBuffer
import java.nio.ByteOrder

/** The ticket of the reveal that follows. The kinds from 3 up to here command a field. */
internal const val REVEAL_TICKET = 16

/** Moves the scroller by signed x and y distances. */
internal const val SCROLL_BY = 17

/** Whether this command moves a scroller, so that a reveal before it must land at once. */
internal fun ByteBuffer.movesScroller(row: Int) = getInt(row + 4).let { it in 1..2 || it == SCROLL_BY }

// Validate the entire batch before changing focus or moving a viewport.
internal fun readSceneCommands(buf: ByteBuffer): ByteBuffer? {
    if (buf.remaining() < 4 || buf.getInt(buf.position()) != 0x45585256) return null
    check(buf.remaining() >= 8) { "truncated EXRV header" }
    buf.int
    val count = buf.int
    check(count in 1..buf.remaining() / 24) { "invalid EXRV count" }
    val rows = buf.slice().order(ByteOrder.LITTLE_ENDIAN)
    rows.limit(count * 24)
    repeat(count) {
        val id = buf.int
        when (val kind = buf.int) {
            0 -> {
                check(LIST_REVEALS)
                buf.position(buf.position() + 16)
            }
            1 -> check(LIST_REVEALS && buf.int in 0..3 && buf.int in 0..3 && buf.int in 0..1 && buf.int == 0)
            2 -> check(LIST_REVEALS && buf.float.isFinite() && buf.long == 0L && buf.int == 0)
            3, 4 -> check(FIELD_COMMANDS && (kind == 4 || id != 0) &&
                buf.long == 0L && buf.long == 0L)
            5, 6 -> check(FIELD_COMMANDS && id != 0 && buf.int >= 0 && buf.int >= 0 && buf.long == 0L)
            REVEAL_TICKET -> check(REVEAL_RESULTS && id != 0 && buf.int in 0..1 && buf.long == 0L && buf.int == 0)
            SCROLL_BY -> check(LIST_REVEALS && buf.float.isFinite() && buf.float.isFinite() && buf.long == 0L)
            else -> check(MARKDOWN_FIELD && kind == 7 && id != 0 && buf.long >= 0L && buf.long == 0L) { "unknown EXRV command" }
        }
    }
    if (MARKDOWN_FIELD) buf.skipFormats(rows)
    return rows
}

// A reveal can aim at the page under a sheet. Each canvas moves only the rows it presents.
internal inline fun <T : Any> ByteBuffer.revealOn(page: T, sheet: T?, reveal: (T) -> Unit) {
    val start = position()
    for (canvas in listOfNotNull(page, sheet)) {
        position(start)
        reveal(canvas)
    }
}
