package exact.android

import android.graphics.Bitmap
import exact.android.images.shrunk
import java.lang.ref.WeakReference
import java.nio.ByteBuffer
import kotlin.math.ceil
import kotlin.math.exp
import kotlin.math.roundToInt
import kotlin.math.sqrt

internal const val IMAGE_BLUR = true
private const val FIT_BITS = 3
private const val BLUR_STEPS = 16f
private const val BLUR_BITS = 13
private const val BASE_DPI = 160f

open class ImageBlurHost : ImageFadeHost() {
    private class Shown(val url: String, val fit: Int, val image: WeakReference<Bitmap>)

    /** The radius of CSS `blur()` in dp, which is a standard deviation. */
    private val radii = HashMap<SceneNode, Float>()
    private val shown = HashMap<SceneNode, Shown>()

    internal fun removeImageBlur(node: SceneNode) {
        radii.remove(node)
        shown.remove(node)
    }

    internal fun SceneState.readImageBlur(node: SceneNode, buf: ByteBuffer) {
        var radius = 0f
        if (buf.get(buf.position()).toInt() == 0x22) {
            buf.get()
            radius = buf.float
        }
        val before = if (radius > 0f) radii.put(node, radius) else radii.remove(node)
        if (radius != (before ?: 0f)) markEnclosingRowDirty(node.id)
    }

    /** The `object-fit` of [node], with its blur if it has one. */
    internal fun imageFit(node: SceneNode, density: Float): Int {
        val radius = radii[node] ?: return node.objectFit
        return blurredFit(node.objectFit, radius * density, density)
    }

    /** Another blur decodes the image again. Until it is [ready], draw what the node showed last. */
    internal fun shownImage(node: SceneNode, ready: Bitmap?): Bitmap? {
        val last = shown[node]
        val image = last?.image?.get()
        if (ready == null) return image.takeIf { last?.url == node.imageUrl && last?.fit == node.objectFit }
        if (image !== ready) shown[node] = Shown(node.imageUrl, node.objectFit, WeakReference(ready))
        return ready
    }
}

/** The [FIT_BITS] bits of [fit], then [BLUR_BITS] for the blur in sixteenths of a device pixel, then the dots per inch. */
internal fun blurredFit(fit: Int, sigmaPx: Float, density: Float): Int {
    val blur = (sigmaPx * BLUR_STEPS).roundToInt().coerceAtMost((1 shl BLUR_BITS) - 1)
    return if (blur == 0) fit else fit or (blur shl FIT_BITS) or ((density * BASE_DPI).roundToInt() shl FIT_BITS + BLUR_BITS)
}

/**
 * Blur the picture that will fill a box of [boxW] by [boxH] pixels, as [ImageBlurHost.imageFit] asks. The edges
 * repeat, as on iOS, so the picture still fills its box.
 *
 * A blurred picture has no detail finer than its standard deviation, so a fifth of that is enough for a pixel.
 */
internal fun Bitmap.blurred(boxW: Int, boxH: Int, blurredFit: Int): Bitmap {
    val fit = blurredFit and FIT_MASK
    val sigma = (blurredFit shr FIT_BITS and (1 shl BLUR_BITS) - 1) / BLUR_STEPS
    // The pixels of the picture for each device pixel, first where it shows at its own size.
    val own = BASE_DPI / (blurredFit shr FIT_BITS + BLUR_BITS)
    val fullW = width
    val fullH = height
    var x = fullW.toFloat() / boxW
    var y = fullH.toFloat() / boxH
    if (fit != FIT_FILL) {
        x = when (fit) {
            FIT_COVER -> minOf(x, y)
            FIT_CONTAIN -> maxOf(x, y)
            FIT_SCALE_DOWN -> maxOf(own, x, y)
            else -> own
        }
        y = x
    }
    val image = shrunk(reduced(fullW, x * sigma), reduced(fullH, y * sigma)).let {
        it.copy(Bitmap.Config.ARGB_8888, true).also { _ -> it.recycle() }
    }
    val w = image.width
    val h = image.height
    val bytes = ByteArray(w * h * 4)
    image.copyPixelsToBuffer(ByteBuffer.wrap(bytes))
    blurLines(bytes, x * sigma * w / fullW, w < fullW, w, 4, h, w * 4)
    blurLines(bytes, y * sigma * h / fullH, h < fullH, h, w * 4, w, 4)
    image.copyPixelsFromBuffer(ByteBuffer.wrap(bytes))
    // The other fits draw a bitmap at its own size or leave room around it, which shows its exact proportions.
    return if (fit == FIT_FILL || fit == FIT_COVER) image else image.shrunk(fullW, fullH)
}

private fun reduced(length: Int, sigma: Float) = (length / maxOf(1f, sigma / 5)).roundToInt().coerceAtLeast(1)

/** Blur [lines] of [length] pixels in place. The pixels of a line are [step] bytes apart, and the lines [pitch]. */
private fun blurLines(bytes: ByteArray, sigma: Float, reduced: Boolean, length: Int, step: Int, lines: Int, pitch: Int) {
    // Averaging into larger pixels and drawing between them blurs by half a pixel already.
    val left = sigma * sigma - if (reduced) 0.25f else 0f
    if (left <= 0f) return
    val weights = FloatArray(ceil(3 * sqrt(left)).toInt() + 1) { exp(-it * it / (2 * left)) }
    val whole = 2 * weights.sum() - weights[0]
    val line = FloatArray(length)
    for (start in 0 until lines) for (channel in 0 until 4) {
        val first = start * pitch + channel
        for (i in 0 until length) line[i] = (bytes[first + i * step].toInt() and 255) / whole
        for (i in 0 until length) {
            var sum = weights[0] * line[i]
            for (d in 1 until weights.size) {
                sum += weights[d] * (line[maxOf(i - d, 0)] + line[minOf(i + d, length - 1)])
            }
            bytes[first + i * step] = (sum + 0.5f).toInt().toByte()
        }
    }
}
