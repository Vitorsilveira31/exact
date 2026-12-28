@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

internal const val FRAME_COUNTS = false
typealias FrameCountActivity = PageActivity

internal inline fun FrameCountActivity.bindFrameCounts(
    owner: OwnerGate,
    handle: () -> Long,
    nowMs: () -> Long,
    drain: () -> Unit,
) {}

internal inline fun FrameCountActivity.countFrames(handle: Long) {}
