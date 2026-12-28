@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")

package exact.android

import android.content.Context
import android.graphics.Color

/**
 * Zero-field theme state stub compiled into Android APKs whose plan declares no semantic colour
 * roles or `accent-color` (`P9`). Even without R8 shrinking (e.g. D8 packaging), this class holds
 * zero palette storage, arrays, or JNI methods. Replaced by `colours/ExactDynamicPalette.kt` when
 * `--has-colour-roles` is `1`.
 */
class ExactThemeState : WindowScheme() {
    fun surfaceArgb(dark: Boolean): Int = if (dark) 0xFF0F172A.toInt() else 0xFFF8FAFC.toInt()

    fun safeAreaArgb(dark: Boolean): Int = if (dark) Color.BLACK else Color.WHITE

    fun sheetSurfaceArgb(dark: Boolean): Int = if (dark) 0xFF1C1B1F.toInt() else 0xFFFFFFFF.toInt()

    fun onSurfaceArgb(dark: Boolean): Int = if (dark) 0xFFF8FAFC.toInt() else 0xFF0F172A.toInt()
}

internal inline fun ExactThemeState.initFrom(context: Context): IntArray? = null
internal inline fun ExactThemeState.sampleFrom(context: Context): IntArray? = null
internal inline fun ExactThemeState.bootSession(handle: Long, first: IntArray?) {}
internal inline fun ExactThemeState.applyToSession(handle: Long, next: IntArray): Boolean = false
internal inline fun ExactThemeState.takePalette(ready: Boolean): IntArray? = null
internal inline fun ExactThemeState.present(next: IntArray) {}

// A local scheme can use the Material baseline without loading the dynamic palette.
internal inline fun ExactThemeState.primaryArgb(dark: Boolean): Int =
    if (dark) 0xFFD0BCFF.toInt() else 0xFF6750A4.toInt()
