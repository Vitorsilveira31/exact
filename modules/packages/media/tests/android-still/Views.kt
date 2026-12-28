package android.view

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Matrix
import android.graphics.SurfaceTexture

open class View(context: Context) {
    var parent: View? = null
    open fun onVisibilityAggregated(visible: Boolean) {}
    open fun onWindowFocusChanged(focused: Boolean) {}
    fun hasWindowFocus() = true
}

open class TextureView(context: Context) : View(context) {
    interface SurfaceTextureListener {
        fun onSurfaceTextureAvailable(texture: SurfaceTexture, width: Int, height: Int)
        fun onSurfaceTextureSizeChanged(texture: SurfaceTexture, width: Int, height: Int)
        fun onSurfaceTextureDestroyed(texture: SurfaceTexture): Boolean
        fun onSurfaceTextureUpdated(texture: SurfaceTexture)
    }

    var surfaceTextureListener: SurfaceTextureListener? = null
    var isOpaque = true
    var width = 360
    var height = 300
    var display: Display? = Display()
    var placement: Matrix? = null
    fun setTransform(matrix: Matrix) { placement = matrix }
    fun getBitmap(width: Int, height: Int) = Bitmap(width, height)
}
