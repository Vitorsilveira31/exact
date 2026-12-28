package android.view

import android.content.Context
import android.graphics.Matrix
import android.graphics.SurfaceTexture

class Display { var rotation = 0 }

open class View(context: Context) {
    var width = 0
    var height = 0
    var focused = false
    var display: Display? = Display()

    fun hasWindowFocus() = focused
    open fun onVisibilityAggregated(visible: Boolean) = Unit
    open fun onWindowFocusChanged(focused: Boolean) = Unit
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
    var placed = Matrix()

    fun setTransform(matrix: Matrix) { placed = matrix }
}
