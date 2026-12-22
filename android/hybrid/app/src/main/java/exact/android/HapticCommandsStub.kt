@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

internal const val HAPTIC_COMMANDS = false
internal inline fun ExactActivity.drainHaptics(handle: Long, crossinline active: () -> Boolean) {}
