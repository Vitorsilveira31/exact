package exact.android

import android.graphics.Paint
import android.graphics.Typeface
import android.graphics.text.LineBreaker
import android.text.Layout
import android.text.StaticLayout
import android.text.TextPaint
import android.util.DisplayMetrics
import android.util.TypedValue
import kotlin.math.ceil

/** The ids of the generic families in `contract/lower/src/fonts.rs`. */
private fun family(id: Int) = when (id) {
    3, 4 -> "serif"
    5, 6 -> "monospace"
    else -> "sans-serif"
}

private fun hundreds(weight: Int) = if (weight == 0) 400 else ((weight + 50) / 100 * 100).coerceIn(100, 900)

/** The name of the style and of the clock's layout that have a family and a weight. */
internal fun widgetFace(id: Int, weight: Int) = "${family(id).replace("-", "_")}_${hundreds(weight)}"

/** Measures a text as the `TextView` in `res/layout/exact_widget_text.xml` lays it out. */
internal class WidgetText(private val metrics: DisplayMetrics) {
    /** The size of a text without one, which follows the person's font size. */
    val body = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 16f, metrics) / metrics.density

    fun paint(size: Float, weight: Int, family: Int, flags: Int, spacing: Float) = TextPaint(Paint.ANTI_ALIAS_FLAG).apply {
        textSize = size * metrics.density
        typeface = Typeface.create(Typeface.create(family(family), Typeface.NORMAL), hundreds(weight), flags and 1 != 0)
        letterSpacing = spacing / size
        fontFeatureSettings = letterFeatures(flags and 2 != 0, spacing != 0f)
    }

    /** The library calls this. Gives the width, the height and the first baseline. */
    fun measure(
        text: String, size: Float, weight: Int, family: Int, flags: Int, lineHeight: Float, spacing: Float,
        width: Float, lines: Int,
    ): FloatArray {
        val paint = paint(size, weight, family, flags, spacing)
        val room = if (width.isInfinite()) ceil(Layout.getDesiredWidth(text, paint)) else Math.round(width * metrics.density).toFloat()
        val layout = StaticLayout.Builder.obtain(text, 0, text.length, paint, room.toInt())
            .setIncludePad(false)
            .setUseLineSpacingFromFallbacks(true)
            .setBreakStrategy(LineBreaker.BREAK_STRATEGY_SIMPLE)
            .setHyphenationFrequency(Layout.HYPHENATION_FREQUENCY_NONE)
            .build()
        val count = if (lines == 0) layout.lineCount else minOf(lines, layout.lineCount)
        val widest = (0 until count).maxOf { ceil(layout.getLineWidth(it)) }
        val natural = paint.getFontMetricsInt(null) / metrics.density
        val baseline = layout.getLineBaseline(0) / metrics.density
        if (lineHeight > 0) return floatArrayOf(widest / metrics.density, count * lineHeight, baseline + (lineHeight - natural) / 2)
        return floatArrayOf(widest / metrics.density, layout.getLineBottom(count - 1) / metrics.density, baseline)
    }
}
