package android.graphics.drawable

import android.content.res.Resources
import android.graphics.Bitmap

abstract class Drawable

class BitmapDrawable(resources: Resources, val bitmap: Bitmap) : Drawable()

class GradientDrawable : Drawable() {
    var cornerRadius = 0f
    fun setColor(color: Int) = Unit
    fun setStroke(width: Int, color: Int) = Unit
}
