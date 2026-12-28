@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")

package exact.android

import android.view.MotionEvent
import dev.exact.shell.ExactAppSurface

internal const val SURFACE_KEYBOARD = false
typealias SurfaceKeyboard = KeyCanvas
internal inline fun SurfaceKeyboard.surfaceTouch(event: MotionEvent, surface: ExactAppSurface, row: ShownSurface) {}
internal inline fun SurfaceKeyboard.syncEditor(surface: ExactAppSurface, row: ShownSurface) {}
internal inline fun SurfaceKeyboard.leaveEditor(surface: ExactAppSurface, pressing: Boolean = false) {}
internal inline fun SurfaceKeyboard.finishSurfacePress() {}
internal inline fun SurfaceKeyboard.blurSurface(id: Int) {}
