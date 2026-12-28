@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER", "UnusedReceiverParameter")
package exact.android

import android.app.Activity

internal const val SCREEN_TURN = false
internal typealias TurnInsets = CornerInsets
typealias WindowPreferences = Boolean

internal data class WindowSample(
    val width: Float, val height: Float, val font: WindowFont, val top: Float, val right: Float,
    val bottom: Float, val left: Float, val keyboard: Float,
)

internal inline fun WindowSample(
    width: Float, height: Float, font: WindowFont, top: Float, right: Float,
    bottom: Float, left: Float, keyboard: Float, turn: Int,
) = WindowSample(width, height, font, top, right, bottom, left, keyboard)

internal inline fun WindowSample.preferences(dark: Boolean): WindowPreferences = dark
internal inline fun ExactWindowInsets.readTurn(activity: Activity, width: Float, height: Float, last: WindowSample?) = 0
internal inline fun WindowSample.sendTurn(handle: Long) = Unit
internal inline fun ExactWindowInsets.watchTurn(activity: Activity) = Unit
