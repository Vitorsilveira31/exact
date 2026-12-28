package exact.modules.exact_clipboard

import android.content.Context
import android.graphics.Bitmap
import android.graphics.ColorSpace
import android.graphics.ImageDecoder
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.io.InputStream
import java.nio.ByteBuffer
import java.nio.file.Files
import java.nio.file.LinkOption

private const val MAX_BYTES = 64 shl 20
private const val MAX_PIXELS = 64_000_000L

private val PNG = byteArrayOf(0x89.toByte(), 'P'.code.toByte(), 'N'.code.toByte(), 'G'.code.toByte())

private fun tooLarge() =
    ExactCallFailure("PAYLOAD_TOO_LARGE", "A copied picture has at most 64 MiB and 64 million pixels")

private fun checkSize(width: Int, height: Int) {
    if (width.toLong() * height > MAX_PIXELS) throw tooLarge()
}

/** Copies a file of the app or a picture of its package. Only a PNG reaches the clipboard. */
internal suspend fun writeImage(context: ExactModuleContext, source: String) {
    val app = checkNotNull(context.androidContext) { "The call has ended" }.applicationContext
    val png = try {
        val bytes = open(app, source).use(::read)
        val bitmap = decode(bytes)
        try {
            // A bitmap can change the pixels, so a PNG that is already upright keeps its own.
            if (bytes.copyOf(PNG.size).contentEquals(PNG) && !hasExif(bytes)) bytes else encode(bitmap)
        } finally {
            bitmap.recycle()
        }
    } catch (_: OutOfMemoryError) {
        throw tooLarge()
    }
    try {
        writePng(context, png)
    } catch (refusal: ExactCallFailure) {
        throw if (refusal.code == "INVALID_PNG") ExactCallFailure("INVALID_IMAGE", refusal.reason) else refusal
    }
}

private fun open(app: Context, source: String): InputStream {
    try {
        if (source.startsWith("app:/")) {
            val path = AppFiles.forApp(app.filesDir, app.cacheDir).path(source)
            if (path != null) return Files.newInputStream(path, LinkOption.NOFOLLOW_LINKS)
        } else {
            // `image src` takes the same spellings.
            val name = source.replace(Regex("^(\\./)+"), "")
            if (name.startsWith("assets/") && name.split('/').none { it.isEmpty() || it.startsWith('.') }) {
                return app.assets.open("app_$name")
            }
        }
    } catch (_: IOException) {
        // The app has no such file.
    }
    throw ExactCallFailure("UNREADABLE_SOURCE", "The source names no picture that the app holds")
}

private fun read(input: InputStream): ByteArray {
    val out = ByteArrayOutputStream()
    val part = ByteArray(64 shl 10)
    while (true) {
        val count = input.read(part)
        if (count < 0) return out.toByteArray()
        if (out.size() + count > MAX_BYTES) throw tooLarge()
        out.write(part, 0, count)
    }
}

/** Decodes upright, as the file's EXIF orientation says, and in sRGB, since a PNG keeps no color profile here. */
private fun decode(bytes: ByteArray): Bitmap = try {
    ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(bytes))) { decoder, info, _ ->
        checkSize(info.size.width, info.size.height)
        decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
        decoder.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB))
    }
} catch (_: IOException) {
    throw ExactCallFailure("INVALID_IMAGE", "Android cannot decode the picture")
}

/** Whether a PNG has EXIF data, which can turn it. */
private fun hasExif(png: ByteArray): Boolean {
    val chunks = ByteBuffer.wrap(png)
    var at = 8L
    while (at + 8 <= png.size) {
        if (chunks.getInt(at.toInt() + 4) == 0x65584966) return true
        at += (chunks.getInt(at.toInt()).toLong() and 0xffffffffL) + 12
    }
    return false
}

private fun encode(bitmap: Bitmap): ByteArray =
    ByteArrayOutputStream().also { bitmap.compress(Bitmap.CompressFormat.PNG, 100, it) }.toByteArray()
