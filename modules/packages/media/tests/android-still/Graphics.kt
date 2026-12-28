package android.graphics

class SurfaceTexture {
    var released = false
    fun release() { released = true }
    fun setDefaultBufferSize(width: Int, height: Int) {}
}

class Matrix {
    var x = 1f
    var y = 1f
    var angle = 0f
    fun setScale(sx: Float, sy: Float, cx: Float, cy: Float) {
        x = sx
        y = sy
    }
    fun postRotate(turn: Float, cx: Float = 0f, cy: Float = 0f) { angle += turn }
    fun postScale(sx: Float, sy: Float, cx: Float = 0f, cy: Float = 0f) {
        x *= sx
        y *= sy
    }
}

data class Bitmap(val width: Int, val height: Int, val turn: Float = 0f, val mirror: Boolean = false) {
    enum class CompressFormat { JPEG }
    fun recycle() {}
    fun compress(format: CompressFormat, quality: Int, stream: java.io.OutputStream): Boolean {
        stream.write("$width $height $turn $mirror".toByteArray())
        return true
    }
    companion object {
        fun createBitmap(src: Bitmap, x: Int, y: Int, w: Int, h: Int, matrix: Matrix, filter: Boolean) =
            Bitmap(w, h, matrix.angle, matrix.x < 0)
    }
}
