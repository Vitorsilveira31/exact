package exact.android

import android.app.PictureInPictureParams
import android.content.Context
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout

/** The base of `AudioActivity`, with callbacks that a test may call and the window that they are about. */
open class HapticActivity : Context() {
    private val features = PackageManager()
    override fun getPackageManager() = features
    open fun onStart() {}
    open fun onResume() {}
    open fun onPause() {}
    open fun onStop() {}
    open fun onDestroy() {}

    /** The views over the page. */
    val content = FrameLayout(this)
    var currentFocus: View? = null
    fun addContentView(view: View, params: ViewGroup.LayoutParams) = content.addView(view, params)

    /** What the small window was last given, and what Android answers. */
    var picture: PictureInPictureParams? = null
    var answer: () -> Boolean = { true }
    var isInPictureInPictureMode = false
    var sentBack = 0
    fun enterPictureInPictureMode(params: PictureInPictureParams): Boolean {
        picture = params
        isInPictureInPictureMode = answer()
        return isInPictureInPictureMode
    }
    fun setPictureInPictureParams(params: PictureInPictureParams) { picture = params }
    fun moveTaskToBack(nonRoot: Boolean): Boolean {
        check(nonRoot)
        sentBack++
        return true
    }
    open fun onPictureInPictureModeChanged(inPicture: Boolean, config: Configuration) {}
}
