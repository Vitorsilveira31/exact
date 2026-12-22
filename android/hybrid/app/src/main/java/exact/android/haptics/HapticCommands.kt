package exact.android

import android.os.Build
import android.view.HapticFeedbackConstants

internal const val HAPTIC_COMMANDS = true

internal object HapticNative {
    @JvmStatic external fun take(handle: Long): IntArray?
}

/** The system effect for an index into the plan's `HAPTIC_KINDS`. */
internal fun hapticConstant(kind: Int, api: Int = Build.VERSION.SDK_INT): Int = when (kind) {
    0 -> HapticFeedbackConstants.CLOCK_TICK // selection
    2, 5 -> HapticFeedbackConstants.CONTEXT_CLICK // impact-light, impact-soft
    4 -> HapticFeedbackConstants.LONG_PRESS // impact-heavy
    7 -> if (api >= 30) HapticFeedbackConstants.CONFIRM else HapticFeedbackConstants.VIRTUAL_KEY // success
    8, 9 -> if (api >= 30) HapticFeedbackConstants.REJECT else HapticFeedbackConstants.LONG_PRESS // warning, error
    else -> HapticFeedbackConstants.KEYBOARD_TAP // impact, impact-medium, impact-rigid
}

/** An activity that is not active drops its cues. */
internal fun ExactActivity.drainHaptics(handle: Long, active: () -> Boolean) {
    val kinds = HapticNative.take(handle) ?: return
    postOwnerResult {
        if (!active()) return@postOwnerResult
        for (kind in kinds) window.decorView.performHapticFeedback(hapticConstant(kind))
    }
}
