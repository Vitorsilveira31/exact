package android.graphics.drawable

import android.graphics.Bitmap

class Icon private constructor(val bitmap: Bitmap) {
    companion object {
        fun createWithBitmap(bitmap: Bitmap) = Icon(bitmap)
    }
}
