package exact.android

import android.app.Activity
import android.view.View
import android.view.WindowInsets

internal fun measureWindow(activity: Activity, density: Float, onResize: (WindowSample) -> Unit): ExactWindowInsets =
    PictureInsets(activity, density, onResize)

/** While [small] is true, and then until the window has grown back, the page keeps its size and insets. */
internal fun ExactWindowInsets.hold(root: View, small: Boolean) = (this as PictureInsets).hold(root, small)

/** Measures a window that can shrink to a small one, of which the page does not hear. */
private class PictureInsets(
    private val activity: Activity, density: Float, onResize: (WindowSample) -> Unit,
) : ExactWindowInsets(activity, density, onResize) {
    private enum class Hold { NONE, SMALL, GROWING }

    private var hold = Hold.NONE

    fun hold(root: View, small: Boolean) {
        hold = if (small) Hold.SMALL else Hold.GROWING
        if (!small) root.requestApplyInsets()
    }

    override fun readInsets(view: View, insets: WindowInsets) {
        if (!holds(view)) super.readInsets(view, insets)
    }

    override fun updateSize(view: View) {
        if (hold == Hold.NONE) return super.updateSize(view)
        // The insets of the grown window come first, so that the page hears of one size.
        if (!holds(view)) view.requestApplyInsets()
    }

    override fun resample(width: Float, height: Float) {
        if (hold == Hold.NONE) super.resample(width, height)
    }

    /** Android can report the end of a small window before the window has the size of its configuration. */
    private fun holds(root: View): Boolean {
        if (hold == Hold.GROWING) {
            val window = root.rootView
            val config = activity.resources.configuration
            // The configuration has whole dp, and can leave out the system bars.
            val grown = window.width / density > config.screenWidthDp - 1 &&
                window.height / density > config.screenHeightDp - 1
            if (grown) hold = Hold.NONE
        }
        return hold != Hold.NONE
    }
}
