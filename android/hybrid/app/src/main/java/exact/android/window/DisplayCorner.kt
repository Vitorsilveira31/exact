package exact.android

import android.os.Build
import android.view.RoundedCorner
import android.view.View
import android.view.WindowInsets

internal const val DISPLAY_CORNER = true

internal object CornerNative {
    @JvmStatic external fun set(handle: Long, radius: Float, nowMs: Long)
}

/** The display's corner radius for `env(-exact-display-corner-radius)`, in dp. */
internal open class CornerInsets {
    // The UI thread measures and the session's owner reads. NaN leaves the name undefined.
    @Volatile
    private var radius = Float.NaN

    /** Returns whether the radius changed. */
    protected fun readCorner(insets: WindowInsets, density: Float): Boolean {
        val next = displayCorner(insets) / density
        // `equals` takes one NaN for another.
        if (next.equals(radius)) return false
        radius = next
        return true
    }

    // Insets that reach a view can have lost what the views above it consumed.
    protected fun readCorner(view: View, insets: WindowInsets, density: Float): Boolean =
        readCorner(view.rootWindowInsets ?: insets, density)

    fun sendCorner(handle: Long, nowMs: Long) = CornerNative.set(handle, radius, nowMs)
}

/** The largest of the corners that Android reports for this window, in pixels. */
private fun displayCorner(insets: WindowInsets): Float {
    if (Build.VERSION.SDK_INT < 31) return Float.NaN
    var largest = -1
    for (position in RoundedCorner.POSITION_TOP_LEFT..RoundedCorner.POSITION_BOTTOM_LEFT) {
        insets.getRoundedCorner(position)?.let { largest = maxOf(largest, it.radius) }
    }
    return if (largest < 0) Float.NaN else largest.toFloat()
}
