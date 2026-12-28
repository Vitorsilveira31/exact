package android.media

import android.os.Handler
import android.view.Surface
import java.nio.ByteBuffer

class ImageReader(private val width: Int, private val height: Int) {
    companion object {
        fun newInstance(w: Int, h: Int, format: Int, count: Int) = ImageReader(w, h)
    }
    val surface = Surface()
    fun setOnImageAvailableListener(listener: ((ImageReader) -> Unit)?, handler: Handler?) {
        surface.capture = { listener?.invoke(this) }
    }
    fun acquireNextImage() = Image(ByteBuffer.allocate(8).putInt(0, width).putInt(4, height))
    fun close() {}
}

class Image(val buffer: ByteBuffer) : AutoCloseable {
    val planes = arrayOf(this)
    override fun close() {}
}
