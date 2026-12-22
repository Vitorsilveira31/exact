package exact.android

import android.os.Build
import android.view.HapticFeedbackConstants as Feedback

internal const val HAPTIC_COMMANDS = true
internal const val ACTION_COMMANDS = true

internal object HapticNative {
    @JvmStatic external fun take(handle: Long): ByteArray?
}

open class HapticActivity : PageActivity() {
    @Volatile internal var resumeToken: Any? = null
        private set

    override fun onResume() {
        super.onResume()
        resumeToken = Any()
    }

    override fun onPause() {
        resumeToken = null
        super.onPause()
    }
}

// Action indices follow exact_plan::HAPTIC_KINDS. Gestures have their own codes.
internal fun hapticFeedback(kind: Byte, sdk: Int): Int? = when (kind.toInt()) {
    0 -> if (sdk >= 34) Feedback.SEGMENT_TICK else Feedback.CLOCK_TICK
    1, 3, 6 -> Feedback.KEYBOARD_TAP
    2, 5 -> Feedback.CONTEXT_CLICK
    4 -> Feedback.LONG_PRESS
    7 -> if (sdk >= 30) Feedback.CONFIRM else Feedback.VIRTUAL_KEY
    8, 9 -> if (sdk >= 30) Feedback.REJECT else Feedback.LONG_PRESS
    else -> null
}

internal inline fun ExactActivity.drainHaptics(handle: Long, crossinline active: () -> Boolean) {
    // Always empty the engine queue, including while paused.
    val token = resumeToken
    val kinds = HapticNative.take(handle) ?: return
    if (token == null) return
    postOwnerResult {
        if (token !== resumeToken || isDestroyed || isFinishing || !active()) return@postOwnerResult
        val view = window.decorView
        for (kind in kinds) {
            val feedback = hapticFeedback(kind, Build.VERSION.SDK_INT) ?: continue
            view.performHapticFeedback(feedback)
        }
    }
}
