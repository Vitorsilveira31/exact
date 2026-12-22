@file:Suppress("UNUSED_PARAMETER")
package exact.android

internal const val HAPTIC_COMMANDS = false
internal const val ACTION_COMMANDS = EXACT_OPEN_URL
typealias HapticActivity = PageActivity

internal inline fun ExactActivity.drainHaptics(handle: Long, crossinline active: () -> Boolean) {}
