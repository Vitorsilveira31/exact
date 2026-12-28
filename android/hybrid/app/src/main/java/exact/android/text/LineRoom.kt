package exact.android

internal const val LINE_ROOM = true

// The engine sends `line-height="-exact-gap(4px)"` as a line height less than zero. Its bits hold
// the height of a line and the room before the next one, in 1/64 dp (`line_and_room` in `named.rs`).

/** The height of every line in dp, or zero where the font gives it. */
internal fun lineOf(height: Float): Float {
    val bits = height.toRawBits()
    return if (bits < 0) (bits ushr 15 and 0xffff) / 64f else height
}

/** The room in dp between one line and the next. */
internal fun lineRoom(height: Float): Float {
    val bits = height.toRawBits()
    return if (bits < 0) (bits and 0x7fff) / 64f else 0f
}
