package exact.android

import android.graphics.Bitmap
import android.graphics.Bitmap.CompressFormat
import android.graphics.Color
import android.graphics.ImageDecoder
import exact.android.images.shrinkTo
import exact.android.images.shrunk
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import kotlin.math.abs

/** A thumbnail keeps a line that is one pixel wide in the file, however the format gets to a smaller size. */
internal fun checkThinLines() {
    for ((format, side) in listOf(CompressFormat.PNG to 600, CompressFormat.JPEG to 1000, CompressFormat.WEBP to 600)) {
        val picture = Bitmap.createBitmap(side, side, Bitmap.Config.ARGB_8888)
        picture.eraseColor(Color.WHITE)
        for (y in 0 until side) picture.setPixel(301, y, Color.BLACK)
        val file = ByteArrayOutputStream().also { picture.compress(format, 100, it) }.toByteArray()
        val thumbnail = ImageDecoder.decodeBitmap(ImageDecoder.createSource(ByteBuffer.wrap(file))) { decoder, info, _ ->
            decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
            decoder.shrinkTo(info, 96, 96, 1 shl 20)
        }.shrunk(96, 96)
        check(thumbnail.width == 96 && thumbnail.height == 96)
        val ink = (0 until 96).sumOf { 255 - Color.green(thumbnail.getPixel(it, 48)) }
        val whole = 255 * 96 / side
        check(ink in whole / 2..whole * 3 / 2) { "The line holds $ink of $whole in a $format thumbnail" }
    }
}

/** A blur turns the edge between black and white into the slope of the normal distribution, at every fit. */
internal fun checkImageBlur() {
    // Green has an edge halfway across, and red one halfway down.
    val picture = Bitmap.createBitmap(400, 400, Bitmap.Config.ARGB_8888)
    fun share(at: Int) = if (at < 200) 0 else 255
    for (i in 0 until 400 * 400) picture.setPixel(i % 400, i / 400, Color.rgb(share(i / 400), share(i % 400), 0))
    for (fit in FIT_FILL..FIT_SCALE_DOWN) for (deviation in listOf(3, 24)) {
        val drawn = if (fit == FIT_NONE) 400 else 200
        val soft = picture.copy(Bitmap.Config.ARGB_8888, false).blurred(200, 200, blurredFit(fit, deviation.toFloat(), 1f))
        check(soft.width == 400 || fit == FIT_FILL || fit == FIT_COVER) { "Fit $fit draws a picture of ${soft.width} pixels" }
        val shown = Bitmap.createScaledBitmap(soft, drawn, drawn, true)
        for ((deviations, share) in listOf(-1 to 0.16f, 0 to 0.5f, 1 to 0.84f)) {
            val at = drawn / 2 + deviations * deviation
            val across = (Color.green(shown.getPixel(at - 1, 100)) + Color.green(shown.getPixel(at, 100))) / 510f
            val down = (Color.red(shown.getPixel(100, at - 1)) + Color.red(shown.getPixel(100, at))) / 510f
            check(abs(across - share) < 0.03f && abs(down - share) < 0.03f) {
                "Fit $fit has $across across and $down down at $deviations times $deviation pixels"
            }
        }
        check(Color.alpha(shown.getPixel(0, 0)) == 255) { "The blur left the edge of the box translucent at fit $fit" }
    }
    // Drawing a cover takes the proportions of the picture from the reduced one.
    val cover = Bitmap.createBitmap(300, 200, Bitmap.Config.ARGB_8888).blurred(100, 80, blurredFit(FIT_COVER, 21f, 1f))
    check(abs(cover.width * 200 - cover.height * 300) <= 150) { "A cover of 3 by 2 became ${cover.width} by ${cover.height}" }
}
