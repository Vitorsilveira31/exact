package exact.android

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import kotlin.math.abs

/** Joins the halves of a stacked video's frame on a blue page (LLP 1042). */
internal object StackedVideoTest {
    private const val BLUE = 0xFF0000FF.toInt()
    private const val RED = 0xFFFF0000.toInt()
    /** The mean of red and blue at a luma of 133 in 255. */
    private const val MIXED = 0xFF85007A.toInt()

    private fun Canvas.fill(color: Int, l: Float, t: Float, r: Float, b: Float) =
        drawRect(l, t, r, b, Paint().apply { this.color = color })

    /**
     * Eight rows of red above eight rows of mask: white, a tinted grey, black, each a part of the width.
     * The rows beside the seam and at the ends have other colors, which must never show.
     */
    private fun frame(canvas: Canvas) {
        canvas.fill(0xFF00FF00.toInt(), 0f, 0f, 1f, 0.5f)
        canvas.fill(RED, 0f, 1 / 16f, 1f, 7 / 16f)
        canvas.fill(0xFF000000.toInt(), 0f, 0.5f, 1f, 1f)
        canvas.fill(-1, 0f, 9 / 16f, 0.25f, 15 / 16f)
        canvas.fill(0xFF609080.toInt(), 0.25f, 9 / 16f, 0.5f, 15 / 16f)
    }

    private fun drawn(fitX: Float, fitY: Float) = Bitmap.createBitmap(40, 40, Bitmap.Config.ARGB_8888).also { page ->
        val canvas = Canvas(page)
        canvas.fill(BLUE, 0f, 0f, 40f, 40f)
        canvas.translate(10f, 10f)
        canvas.drawStackedFrame(8f, 20f, 20f, fitX, fitY, stackedVideoMask(), ::frame)
        canvas.fill(-1, 0f, 0f, 1f, 1f)
    }

    private fun Bitmap.shows(x: Int, y: Int, color: Int, label: String) {
        val found = getPixel(x, y)
        val near = (0..24 step 8).all { abs((found ushr it and 255) - (color ushr it and 255)) <= 2 }
        check(near) { "$label at $x, $y: ${Integer.toHexString(found)} instead of ${Integer.toHexString(color)}" }
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val whole = drawn(1f, 1f)
        for (y in listOf(11, 20, 29)) {
            whole.shows(12, y, RED, "a white mask")
            whole.shows(17, y, MIXED, "a grey mask")
            whole.shows(25, y, BLUE, "a black mask")
        }
        whole.shows(9, 20, BLUE, "beside the box")
        whole.shows(10, 10, -1, "what the page draws later")
        // `contain` in a box that is too wide, and `cover` in one that is too low.
        val contained = drawn(0.5f, 1f)
        contained.shows(12, 20, BLUE, "beside the contained picture")
        contained.shows(16, 20, RED, "the contained picture")
        val covering = drawn(1f, 2f)
        covering.shows(12, 29, RED, "the covering picture")
        covering.shows(12, 31, BLUE, "below the box")
        println("StackedVideoTest passed")
    }
}
