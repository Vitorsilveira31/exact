package android.graphics

import java.nio.ByteBuffer
import javax.imageio.ImageIO

class ImageDecoder {
    val mimeType = "image/png"
    fun setTargetSize(width: Int, height: Int) = check(width == 1 && height == 1)
    fun recycle() {}

    companion object {
        fun createSource(bytes: ByteBuffer) = bytes
        fun decodeBitmap(bytes: ByteBuffer, header: (ImageDecoder, ImageDecoder, ByteBuffer) -> Unit): ImageDecoder {
            require(ImageIO.read(bytes.array().inputStream()) != null)
            return ImageDecoder().also { header(it, it, bytes) }
        }
    }
}
