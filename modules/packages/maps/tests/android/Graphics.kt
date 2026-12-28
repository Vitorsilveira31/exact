package android.graphics

import android.util.DisplayMetrics
import java.io.InputStream

object Color {
    const val BLACK = -0x1000000
    const val WHITE = -1
    const val TRANSPARENT = 0
    @JvmStatic fun red(color: Int) = (color shr 16) and 255
    @JvmStatic fun green(color: Int) = (color shr 8) and 255
    @JvmStatic fun blue(color: Int) = color and 255
    @JvmStatic fun argb(alpha: Int, red: Int, green: Int, blue: Int) = (alpha shl 24) or (red shl 16) or (green shl 8) or blue
}

data class Insets(@JvmField val left: Int, @JvmField val top: Int, @JvmField val right: Int, @JvmField val bottom: Int) {
    companion object {
        @JvmField val NONE = Insets(0, 0, 0, 0)
        fun of(left: Int, top: Int, right: Int, bottom: Int) = Insets(left, top, right, bottom)
        fun max(a: Insets, b: Insets) =
            Insets(maxOf(a.left, b.left), maxOf(a.top, b.top), maxOf(a.right, b.right), maxOf(a.bottom, b.bottom))
    }
}

/** The screen has 320 pixels to the inch. */
class Bitmap(val width: Int, val height: Int) {
    enum class Config { ARGB_8888 }
    companion object { fun createBitmap(width: Int, height: Int, config: Config) = Bitmap(width, height) }

    /** The text drawn on it and its color. */
    var said = ""
    var ink = 0
    var fade: RadialGradient? = null
    var density = 0
    fun getScaledWidth(metrics: DisplayMetrics) = width * 320 / density
    fun getScaledHeight(metrics: DisplayMetrics) = height * 320 / density
}

object BitmapFactory {
    fun decodeStream(stream: InputStream): Bitmap? = Bitmap(stream.read(), stream.read())
}

class RectF(@JvmField val left: Float, @JvmField val top: Float, @JvmField val right: Float, @JvmField val bottom: Float)

class Typeface { companion object { @JvmField val DEFAULT_BOLD = Typeface() } }

open class Shader { enum class TileMode { CLAMP } }

data class RadialGradient(
    val x: Float, val y: Float, val radius: Float, val center: Int, val edge: Int, val mode: Shader.TileMode,
) : Shader()

class Paint(flags: Int) {
    enum class Align { CENTER }
    companion object { const val ANTI_ALIAS_FLAG = 1 }
    var color = 0
    var shader: Shader? = null
    var textSize = 0f
    var textAlign: Align? = null
    var typeface: Typeface? = null
    fun ascent() = -textSize
    fun descent() = textSize / 4
}

class Canvas(private val bitmap: Bitmap) {
    fun drawArc(rect: RectF, start: Float, sweep: Float, center: Boolean, paint: Paint) {
        bitmap.said = "$start $sweep"
        bitmap.ink = paint.color
        bitmap.fade = paint.shader as? RadialGradient
    }

    fun drawText(text: String, x: Float, y: Float, paint: Paint) {
        bitmap.said = text
        bitmap.ink = paint.color
    }
}

class PointF(@JvmField val x: Float, @JvmField val y: Float)
