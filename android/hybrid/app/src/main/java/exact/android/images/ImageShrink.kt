package exact.android.images

import android.graphics.Bitmap
import android.graphics.ImageDecoder
import kotlin.math.ceil

private const val MAX_SIDE = 2048

/** The side to decode at for a side of [pixels], so that boxes of nearly one size share a picture. */
internal fun bucket(pixels: Int) = (pixels.coerceIn(32, MAX_SIDE) + 31) and -32

/** The width and height to keep of a picture of [w] by [h] in a box of [boxW] by [boxH], or null to keep all of it. */
internal fun keptSize(w: Int, h: Int, boxW: Int, boxH: Int): Pair<Int, Int>? {
    val scale = maxOf(minOf(boxW, MAX_SIDE).toFloat() / w, minOf(boxH, MAX_SIDE).toFloat() / h)
    if (scale >= 1f) return null
    return ceil(w * scale).toInt().coerceAtLeast(1) to ceil(h * scale).toInt().coerceAtLeast(1)
}

/**
 * Choose the size to decode at before [shrunk] averages the rest.
 *
 * ImageDecoder reaches a target size by leaving out rows and columns, so a thin line can vanish from a thumbnail.
 * WebP averages to any size, and JPEG does so in steps of 2, 4 and 8. Decode other images whole while they have at
 * most [pixels] pixels.
 */
internal fun ImageDecoder.shrinkTo(info: ImageDecoder.ImageInfo, width: Int, height: Int, pixels: Int) {
    if (info.mimeType == "image/webp") return setTargetSize(width, height)
    setTargetSampleSize(shrinkSample(info.mimeType, info.size.width, info.size.height, width, height, pixels))
}

/** The part of the rows and columns of a picture of [w] by [h] that [shrinkTo] decodes. */
internal fun shrinkSample(type: String, w: Int, h: Int, width: Int, height: Int, pixels: Int): Int {
    val most = minOf(w / width, h / height)
    val step = if (type == "image/jpeg") Integer.highestOneBit(most.coerceIn(1, 8)) else 1
    var sample = step
    while (sample + step <= most && (w / sample).toLong() * (h / sample) > pixels) sample += step
    return sample
}

/** Halve each side while it is at least twice the size, so that every pixel counts, then scale to the size. */
internal fun Bitmap.shrunk(width: Int, height: Int): Bitmap {
    var image = this
    fun scale(w: Int, h: Int) {
        val next = Bitmap.createScaledBitmap(image, w, h, true)
        if (next !== image) image.recycle()
        image = next
    }
    fun half(from: Int, to: Int) = if (from >= 2 * to) from / 2 else from
    while (image.width >= 2 * width || image.height >= 2 * height) {
        scale(half(image.width, width), half(image.height, height))
    }
    scale(width, height)
    return image
}
