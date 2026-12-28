@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER", "UnusedReceiverParameter")
package exact.android

internal const val POINTERS = false

internal inline fun sendPointers(handle: Long, nowMs: Long) = false
internal inline fun ExactActivity.watchPointers(
    owner: OwnerGate,
    noinline handle: () -> Long,
    noinline nowMs: () -> Long,
    noinline drain: () -> Unit,
) = Unit
