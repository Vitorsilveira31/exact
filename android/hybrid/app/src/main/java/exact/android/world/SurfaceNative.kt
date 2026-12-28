package exact.android

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Typeface
import android.util.LruCache
import dev.exact.shell.ExactAppSurface
import java.nio.ByteBuffer
import java.nio.ByteOrder

internal object SurfaceNative {
    /** The mounted surfaces, or null when they are as in the last answer. */
    @JvmStatic external fun takeShown(session: Long): ByteArray?

    /** Whether the page has the canvas, and so heard the text. */
    @JvmStatic external fun report(
        session: Long,
        node: Int,
        generation: Int,
        failed: Boolean,
        text: String,
        nowMs: Long,
    ): Boolean
}

/** One surface's frame thread owns its paints. The grid has already scaled the em to pixels. */
internal class SurfaceGlyphs(private val registry: ExactFontRegistry) : ExactAppSurface.Glyphs {
    private data class Face(val name: String, val weight: Int, val italic: Boolean)
    private val faces = LruCache<Face, Typeface>(16)
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = Color.WHITE }
    private val bounds = Rect()

    private fun face(key: Face): Typeface {
        faces.get(key)?.let { return it }
        val base = when (key.name.lowercase()) {
            "ui-monospace", "monospace" -> Typeface.MONOSPACE
            "system-ui", "-apple-system", "ui-sans-serif", "sans-serif", "ui-rounded" -> Typeface.SANS_SERIF
            "ui-serif", "serif" -> Typeface.SERIF
            else -> {
                registry.resolveTypefaceByName(key.name, key.weight, key.italic)?.let {
                    faces.put(key, it)
                    return it
                }
                Typeface.create(key.name, Typeface.NORMAL)
            }
        }
        return Typeface.create(base, key.weight, key.italic).also { faces.put(key, it) }
    }

    override fun draw(name: String, weight: Int, italic: Boolean, size: Float, text: String?): ByteArray? {
        paint.typeface = face(Face(name, weight.coerceIn(100, 900), italic))
        paint.textSize = size
        if (text == null) {
            return ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN)
                .putFloat(paint.measureText("0")).putFloat(-paint.ascent()).putFloat(paint.descent()).array()
        }
        // hasGlyph requires a single glyph. Several glyphs can make one accented character.
        if (!paint.hasGlyph(text)) {
            var start = 0
            while (start < text.length) {
                val code = text.codePointAt(start)
                val end = start + Character.charCount(code)
                // Joiners and variation selectors have no visible glyph of their own.
                if (code !in 0x200C..0x200D && code !in 0xFE00..0xFE0F && code !in 0xE0100..0xE01EF &&
                    !paint.hasGlyph(text.substring(start, end))) return null
                start = end
            }
        }
        paint.getTextBounds(text, 0, text.length, bounds)
        if (bounds.isEmpty) return ByteArray(16)
        bounds.inset(-1, -1)
        val w = bounds.width()
        val h = bounds.height()
        if (w !in 1..2048 || h !in 1..2048) return null
        val bitmap = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        try {
            Canvas(bitmap).drawText(text, -bounds.left.toFloat(), -bounds.top.toFloat(), paint)
            val result = ByteBuffer.allocate(16 + bitmap.byteCount).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(w).putInt(h).putInt(bounds.left).putInt(-bounds.top)
            bitmap.copyPixelsToBuffer(result)
            return result.array()
        } finally {
            bitmap.recycle()
        }
    }
}
