package android.widget

import android.content.Context
import android.graphics.Bitmap
import android.view.View

open class FrameLayout(context: Context) : View(context) {
    val children = mutableListOf<View>()
    fun addView(view: View) {
        check(view.parent == null)
        children.add(view)
        view.parent = this
    }
    fun removeView(view: View) {
        children.remove(view)
        view.parent = null
    }
}

class ImageView(context: Context) : View(context) {
    enum class ScaleType { CENTER_CROP }
    var scaleType: ScaleType? = null
    var image: Bitmap? = null
    fun setImageBitmap(value: Bitmap?) { image = value }
}
