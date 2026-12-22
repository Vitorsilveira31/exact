package exact.android

import android.view.HapticFeedbackConstants as Effect

/** The host receives an index into the plan's kinds, so this test takes their names in that order. */
object HapticCommandsTest {
    @JvmStatic
    fun main(kinds: Array<String>) {
        for ((index, kind) in kinds.withIndex()) {
            val (current, api29) = when (kind) {
                "selection" -> Effect.CLOCK_TICK to Effect.CLOCK_TICK
                "impact-light", "impact-soft" -> Effect.CONTEXT_CLICK to Effect.CONTEXT_CLICK
                "impact", "impact-medium", "impact-rigid" -> Effect.KEYBOARD_TAP to Effect.KEYBOARD_TAP
                "impact-heavy" -> Effect.LONG_PRESS to Effect.LONG_PRESS
                "success" -> Effect.CONFIRM to Effect.VIRTUAL_KEY
                "warning", "error" -> Effect.REJECT to Effect.LONG_PRESS
                else -> error("no Android effect for $kind")
            }
            check(hapticConstant(index, 30) == current) { kind }
            check(hapticConstant(index, 29) == api29) { "$kind on API 29" }
        }
    }
}
