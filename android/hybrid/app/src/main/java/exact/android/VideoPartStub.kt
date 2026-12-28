@file:Suppress("UNUSED_PARAMETER")

package exact.android

/** Every video of this app plays its whole file. Callers test this, so the compiler drops the calls below. */
internal const val VIDEO_PART = false
internal typealias VideoPart = Any

internal fun videoPart(look: () -> Unit): VideoPart = look
internal val VideoPart.start get() = 0
internal val VideoPart.whole get() = true
internal fun VideoPart.validate(length: Int) {}
internal val VideoPart.changed get() = false
internal fun VideoPart.take(raw: String?) = ""
internal fun VideoPart.enter(of: Any) {}
internal fun VideoPart.joins(of: Any) {}
internal fun VideoPart.turns(plays: Boolean) = false
internal fun VideoPart.advance(): Boolean? = null
internal fun VideoPart.end(length: Int) = length
internal fun VideoPart.within(ms: Int, length: Int) = ms
internal fun VideoPart.left(at: Int, length: Int, rate: Float): Long? = null
internal fun VideoPart.rest() {}
internal fun VideoPart.lookIn(ms: Long) {}
