@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")

package exact.android

/** A build whose plan reads `refusedReason` or `refusedSeq` compiles `Refusals.kt` in place of this file. */
internal typealias RefusedUpdates = Any

internal inline fun <T> refusing(session: Long, reason: String, step: () -> T): T = step()

internal inline fun <T> refusing(
    session: Long,
    reason: String,
    expected: (Throwable) -> Boolean,
    step: () -> T,
): T = step()

internal inline fun RefusedUpdates.publishRefusal(session: Long, app: () -> Long) {}

internal inline fun ExactActivity.followRefusals() {}
