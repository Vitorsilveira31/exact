@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

/** For an app without live activities. The compiler drops every call. */
internal const val LIVE_UPDATES = false
internal typealias LiveUpdateSlot = Any

internal inline fun liveUpdateHost(
    activity: ExactActivity,
    owner: OwnerGate,
    handleProvider: () -> Long,
    elapsedMs: () -> Long,
    onChanged: () -> Unit,
): LiveUpdateSlot? = null

internal inline fun LiveUpdateSlot.listen() {}
internal inline fun LiveUpdateSlot.open(handle: Long) {}
internal inline fun LiveUpdateSlot.drain(handle: Long) {}
internal inline fun LiveUpdateSlot.refresh() {}
internal inline fun LiveUpdateSlot.permissionResult(code: Int): Boolean = false
internal inline fun LiveUpdateSlot.retire() {}
