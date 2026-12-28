package android.graphics

import java.awt.image.BufferedImage
import java.io.IOException
import java.io.OutputStream
import java.nio.ByteBuffer
import javax.imageio.ImageIO

class ColorSpace private constructor() {
    enum class Named { SRGB }

    companion object {
        private val srgb = ColorSpace()

        @JvmStatic
        fun get(name: Named): ColorSpace = srgb
    }
}

class Bitmap(private val pixels: BufferedImage) {
    enum class CompressFormat { PNG }

    private var recycled = false

    fun compress(format: CompressFormat, quality: Int, out: OutputStream): Boolean {
        check(format == CompressFormat.PNG && !recycled)
        return ImageIO.write(pixels, "png", out)
    }

    fun recycle() {
        recycled = true
        decoded -= 1
    }

    companion object {
        /** The bitmaps that no one has recycled. */
        @JvmStatic
        var decoded = 0
    }
}

/** Decodes as Java does. A device turns every picture as its Exif says, and this only a PNG. */
class ImageDecoder private constructor() {
    class Source(val bytes: ByteBuffer)
    class Size(val width: Int, val height: Int)
    class ImageInfo(val size: Size)
    fun interface OnHeaderDecodedListener {
        fun onHeaderDecoded(decoder: ImageDecoder, info: ImageInfo, source: Source)
    }

    var allocator = 0
    private var space: ColorSpace? = null

    fun setTargetColorSpace(value: ColorSpace) {
        space = value
    }

    companion object {
        const val ALLOCATOR_SOFTWARE = 1

        @JvmStatic
        var exhausted = false

        @JvmStatic
        fun createSource(bytes: ByteBuffer) = Source(bytes)

        /** The PNG of the tests asks for a quarter turn to the right. */
        private fun turned(stored: BufferedImage, source: Source): BufferedImage {
            if ("eXIf" !in source.bytes.array().decodeToString()) return stored
            val upright = BufferedImage(stored.height, stored.width, stored.type)
            for (x in 0 until stored.width) for (y in 0 until stored.height) {
                upright.setRGB(stored.height - 1 - y, x, stored.getRGB(x, y))
            }
            return upright
        }

        @JvmStatic
        fun decodeBitmap(source: Source, listener: OnHeaderDecodedListener): Bitmap {
            val stream = ImageIO.createImageInputStream(source.bytes.array().inputStream())
            val reader = ImageIO.getImageReaders(stream).asSequence().firstOrNull() ?: throw IOException("unknown format")
            reader.input = stream
            val decoder = ImageDecoder()
            // The app may refuse a picture by its header, before its pixels take memory.
            listener.onHeaderDecoded(decoder, ImageInfo(Size(reader.getWidth(0), reader.getHeight(0))), source)
            check(decoder.allocator == ALLOCATOR_SOFTWARE && decoder.space != null)
            if (exhausted) throw OutOfMemoryError()
            return Bitmap(turned(reader.read(0), source)).also { Bitmap.decoded += 1 }
        }
    }
}
