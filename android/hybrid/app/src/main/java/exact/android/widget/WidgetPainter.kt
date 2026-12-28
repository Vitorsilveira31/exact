package exact.android

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.ImageDecoder
import exact.android.images.bucket
import exact.android.images.keptSize
import exact.android.images.shrinkSample
import exact.android.images.shrinkTo
import exact.android.images.shrunk
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.roundToInt

/** A box that `RemoteViews` cannot show as a view, in the pixels that it takes on the screen. */
internal class Painting(val item: WidgetItem, val width: Int, val height: Int) {
    lateinit var light: Bitmap
    /** The same bitmap as [light] if the box looks alike in both. */
    lateinit var dark: Bitmap
}

/** Paints the boxes of a widget once, with the painter of the app's canvas. */
internal class WidgetPainter(private val context: Context) {
    private val metrics = context.resources.displayMetrics
    private val sizes = HashMap<String, BitmapFactory.Options?>()

    /**
     * The bytes for all bitmaps of one update. The system refuses an update whose bitmaps hold more than one
     * and a half screens of pixels:
     * https://developer.android.com/reference/android/appwidget/AppWidgetManager#updateAppWidget(int,%20android.widget.RemoteViews)
     */
    private val room = 6L * metrics.widthPixels * metrics.heightPixels
    /** A larger picture is decoded in part, so that it takes at most half of the room. */
    private val pixels = (room / 8).toInt()

    /** Paints all of [paintings], which are one update. Too many pixels make each painting coarser. */
    fun paint(paintings: List<Painting>) {
        var scale = 1f
        while (bytes(paintings, scale) > room && scale > 0.02f) scale *= 0.9f
        for (painting in paintings) {
            val picture = decode(painting, scale)
            painting.light = paint(painting, scale, picture, dark = false)
            painting.dark = if (painting.item.changes) paint(painting, scale, picture, dark = true) else painting.light
            picture?.recycle()
        }
    }

    private fun scaled(length: Int, scale: Float) = maxOf(1, (length * scale).roundToInt())

    /** What the bitmaps take, with the largest picture that is in memory beside them. */
    internal fun bytes(paintings: List<Painting>, scale: Float): Long {
        val painted = paintings.sumOf {
            4L * scaled(it.width, scale) * scaled(it.height, scale) * (if (it.item.changes) 2 else 1)
        }
        return painted + (paintings.maxOfOrNull { decoded(it, scale) } ?: 0)
    }

    private fun size(painting: Painting): BitmapFactory.Options? {
        val name = painting.item.picture
        if (name.isEmpty() || painting.item.symbol) return null
        return sizes.getOrPut(name) {
            val header = BitmapFactory.Options().apply { inJustDecodeBounds = true }
            try {
                context.assets.open("app_$name").use { BitmapFactory.decodeStream(it, null, header) }
            } catch (_: IOException) {
                return@getOrPut null
            }
            header.takeIf { it.outWidth > 0 && it.outHeight > 0 }
        }
    }

    private fun kept(size: BitmapFactory.Options, painting: Painting, scale: Float) = keptSize(
        size.outWidth, size.outHeight, bucket(scaled(painting.width, scale)), bucket(scaled(painting.height, scale)),
    )

    /** The bytes of the picture of [painting] when it is decoded, before it is shrunk to its box. */
    private fun decoded(painting: Painting, scale: Float): Long {
        val size = size(painting) ?: return 0
        val (width, height) = kept(size, painting, scale) ?: return 4L * size.outWidth * size.outHeight
        if (size.outMimeType == "image/webp") return 4L * width * height
        val sample = shrinkSample(size.outMimeType.orEmpty(), size.outWidth, size.outHeight, width, height, pixels)
        return 4L * (size.outWidth / sample) * (size.outHeight / sample)
    }

    /** The picture as the app's `ImageStore` keeps it for a box of this size. */
    private fun decode(painting: Painting, scale: Float): Bitmap? {
        val kept = kept(size(painting) ?: return null, painting, scale)
        val source = ImageDecoder.createSource(context.assets, "app_${painting.item.picture}")
        return try {
            val whole = ImageDecoder.decodeBitmap(source) { decoder, info, _ ->
                decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                if (kept != null) decoder.shrinkTo(info, kept.first, kept.second, pixels)
            }
            if (kept == null) whole else whole.shrunk(kept.first, kept.second)
        } catch (_: IOException) {
            null
        }
    }

    private fun paint(painting: Painting, scale: Float, picture: Bitmap?, dark: Boolean): Bitmap {
        val item = painting.item
        val density = metrics.density * scale
        val bitmap = Bitmap.createBitmap(scaled(painting.width, scale), scaled(painting.height, scale), Bitmap.Config.ARGB_8888)
        val (w, h) = bitmap.width.toFloat() to bitmap.height.toFloat()
        val canvas = Canvas(bitmap)
        val scene = SceneState()
        val node = item.node(dark)
        val painter = CanvasPrimitives(density, TextMeasurer(density), ExactVectorRenderer(context.assets), ExactThemeState())
        val gradient = if (dark) item.darkGradient else item.lightGradient
        if (gradient.isNotEmpty()) scene.gradients.applyTail(gradientTail(node.id, gradient), scene, whole = true)
        painter.drawBackground(canvas, scene, node, w, h, node.isRound)
        when {
            item.symbol -> painter.drawSymbol(canvas, node, w, h, ExactSymbolRenderer(), 0)
            picture != null -> painter.drawFittedBitmap(canvas, picture, node, w, h, node.isRound)
            PROGRESS && item.progress.isNotEmpty() -> canvas.drawProgress(node, w, h, density, painter.fillPaint, 0)
        }
        if (BORDER_PATTERNS) painter.strokePaint.patterns = item.patterns
        painter.drawBorders(canvas, node, w, h, node.isRound)
        return bitmap
    }

    /** One gradient as `gradients/ExactGradients.kt` reads the table of a whole scene. */
    private fun gradientTail(node: Int, layers: String): ByteBuffer {
        val tail = ByteBuffer.allocate(17 + layers.length / 2).order(ByteOrder.LITTLE_ENDIAN)
        tail.putInt(0x45584752).put(1).putInt(0).putInt(1).putInt(node)
        for (byte in layers.chunked(2)) tail.put(byte.toInt(16).toByte())
        tail.flip()
        return tail
    }
}

private fun WidgetItem.node(dark: Boolean) = SceneNode(1).also {
    it.width = width
    it.height = height
    it.bgColor = if (dark) this.dark else light
    val (top, right, bottom, left) = borders
    it.borderTop = top
    it.borderRight = right
    it.borderBottom = bottom
    it.borderLeft = left
    val (topInk, rightInk, bottomInk, leftInk) = if (dark) borderInks.takeLast(4) else borderInks
    it.borderColorTop = topInk
    it.borderColorRight = rightInk
    it.borderColorBottom = bottomInk
    it.borderColorLeft = leftInk
    it.radiusTL = radii[0]
    it.radiusTR = radii[2]
    it.radiusBR = radii[4]
    it.radiusBL = radii[6]
    val down = floatArrayOf(radii[1], radii[3], radii[5], radii[7])
    if (down.indices.any { corner -> down[corner] != radii[2 * corner] }) it.radiiY = down
    it.imageUrl = picture
    it.objectFit = fit
    if (tint.isNotEmpty()) {
        it.textColor = tint[if (dark) 1 else 0]
        it.textFlags = 16
    }
    if (progress.isNotEmpty()) {
        it.flags = FLAG_AX_VALUED
        it.axValue = progress.toInt()
    }
}
