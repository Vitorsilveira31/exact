package android.graphics

class Path

class Canvas(private val bitmap: Bitmap? = null) {
    fun drawText(text: String, x: Float, y: Float, paint: Paint) {
        check(x == 2f && y == 3f && paint.color == Color.WHITE)
        bitmap!!.pixel = if (text == "🙂") 0xff0088aa.toInt() else Color.WHITE
    }
    fun save() = if (empty) 1 else 0
    fun clipPath(path: Path) { empty = true }
    fun restoreToCount(save: Int) { empty = save == 1 }

    val isHardwareAccelerated = true
    val maximumBitmapWidth = 4096
    val maximumBitmapHeight = 4096
    var empty = false
    var pixels = emptyList<Int>()

    fun clipRect(l: Float, t: Float, r: Float, b: Float) {
        empty = empty || r <= l || b <= t
    }

    var scaleX = 1f
    var scaleY = 1f
    fun scale(x: Float, y: Float) {
        scaleX = x
        scaleY = y
    }
}

object Color { const val WHITE = -1 }

class Rect {
    val isEmpty = false
    var left = -1
    var top = -2
    fun inset(x: Int, y: Int) {
        left += x
        top += y
    }
    fun width() = 3
    fun height() = 3
}

class Bitmap {
    enum class Config { ARGB_8888 }
    var pixel = 0
    val byteCount = 36
    fun copyPixelsToBuffer(out: java.nio.ByteBuffer) { out.putInt(pixel) }
    fun recycle() {}
    companion object {
        fun createBitmap(w: Int, h: Int, config: Config) = Bitmap()
    }
}

class Typeface(val name: String) {
    companion object {
        val MONOSPACE = Typeface("mono")
        val DEFAULT = Typeface("default")
        val SERIF = Typeface("serif")
        val SANS_SERIF = Typeface("sans")
        const val NORMAL = 0
        fun create(name: String, style: Int) = Typeface(name)
        fun create(base: Typeface, weight: Int, italic: Boolean) = base
    }
}

class Paint(flags: Int) {
    companion object { const val ANTI_ALIAS_FLAG = 1 }
    lateinit var typeface: Typeface
    var textSize = 0f
    var color = 0
    fun measureText(text: String) = when (typeface.name) {
        "mono" -> 7f
        "serif" -> 8f
        "sans" -> 9f
        else -> 0f
    }
    fun ascent() = -textSize
    fun descent() = 2f
    fun hasGlyph(text: String) = text != "\uFFFF" && text.codePointCount(0, text.length) == 1
    fun getTextBounds(text: String, start: Int, end: Int, bounds: Rect) {
        bounds.left = -1
        bounds.top = -2
    }
}
