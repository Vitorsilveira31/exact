package exact.android

import android.graphics.Typeface
import java.nio.ByteBuffer
import java.nio.ByteOrder

class ExactFontRegistry() {
    var calls = 0
    fun resolveTypefaceByName(name: String, weight: Int, italic: Boolean): Typeface? {
        if (name != "Term") return null
        check(weight == 700 && italic)
        calls++
        return Typeface.MONOSPACE
    }
}

fun main() {
    val fonts = ExactFontRegistry()
    val glyphs = SurfaceGlyphs(fonts)
    fun draw(text: String?, name: String = "Term") =
        glyphs.draw(name, 700, true, 16f, text)?.let { ByteBuffer.wrap(it).order(ByteOrder.LITTLE_ENDIAN) }
    for ((text, pixel) in listOf("A" to -1, "🙂" to 0xff0088aa.toInt(), "a\u0301" to -1)) {
        val data = draw(text)!!
        check(data.remaining() == 52)
        check(List(5) { data.int } == listOf(3, 3, -2, 3, pixel))
    }
    check(draw("\uFFFF") == null)
    val missing = draw("\uFFFF\u0301") == null
    val widths = listOf("UI-Monospace", "ui-serif", "ui-sans-serif", "UI-Rounded").map { draw(null, it)!!.float }
    check(missing && widths == listOf(7f, 8f, 9f, 9f) && fonts.calls == 1) {
        "missing blank=$missing widths=$widths page lookups=${fonts.calls}"
    }
}
