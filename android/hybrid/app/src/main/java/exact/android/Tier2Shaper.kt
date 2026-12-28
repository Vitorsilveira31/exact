package exact.android

import android.graphics.Paint
import android.graphics.Typeface
import android.graphics.fonts.FontVariationAxis
import android.graphics.text.PositionedGlyphs.NO_OVERRIDE
import android.graphics.text.TextRunShaper
import android.icu.text.BreakIterator
import android.os.Build
import java.io.ByteArrayOutputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Locale
import kotlin.math.abs
import kotlin.math.roundToInt

/**
 * Session-owned Android Tier-2 shaping bridge called by `exact-text-android` over JNI
 * (`LLP 1186` §5.4, `LLP 1186.003`, `P12`).
 *
 * Each `ExactActivity` session creates its own [Tier2Shaper] bound to that session's
 * [ExactFontRegistry] (`TextMeasurer.tier2Shaper`), eliminating process-wide mutable font state
 * and preventing destroyed Activities' `AssetManager` references from leaking across sessions.
 *
 * Uses Android API 31+ `TextRunShaper.shapeTextRun` (`PositionedGlyphs`) for native Android
 * platform glyph IDs, advances, offsets, and resolved font faces, with a clean pre-API-31
 * `Paint.getTextRunAdvances` fallback, plus Android ICU `BreakIterator.getLineInstance` for
 * SA-script (Thai/Myanmar/Khmer) word breaks.
 */
class Tier2Shaper(
    private val fontRegistry: ExactFontRegistry? = null,
    density: Float = 1f,
) {
    // Before API 31, StaticLayout draws the text again at display density.
    // Round advances and metrics at that size, then return them in layout units.
    private val scale = if (Build.VERSION.SDK_INT < 31 && density.isFinite() && density > 0f) density else 1f

    internal fun makePaint(faceKey: String, sizePx: Float, weight: Int, langTag: String): Paint {
        // Native glyph positions are in dp. Keep fractional advances until drawing.
        val paint = if (Build.VERSION.SDK_INT >= 31) {
            Paint(Paint.ANTI_ALIAS_FLAG or Paint.SUBPIXEL_TEXT_FLAG or Paint.LINEAR_TEXT_FLAG)
        } else {
            Paint(Paint.ANTI_ALIAS_FLAG)
        }
        paint.textSize = sizePx
        val isBold = weight >= 600 || faceKey.contains(":bold")
        val isItalic = faceKey.contains(":italic")
        val size = (sizePx / scale).roundToInt()
        val customTypeface = when {
            faceKey.startsWith("stack:") -> fontRegistry?.resolveStackKeyTypeface(faceKey, weight, isItalic, size)
            faceKey.startsWith("family:") -> {
                val rawName = faceKey.removePrefix("family:").substringBefore(':')
                fontRegistry?.resolveTypefaceByName(rawName, weight, isItalic, size)
            }
            else -> null
        }
        if (customTypeface != null) {
            paint.typeface = customTypeface
        } else {
            val baseFamily = when {
                faceKey.startsWith("serif") -> Typeface.SERIF
                faceKey.startsWith("monospace") -> Typeface.MONOSPACE
                else -> Typeface.SANS_SERIF
            }
            paint.typeface = if (Build.VERSION.SDK_INT >= 28) {
                Typeface.create(baseFamily, weight.coerceIn(100, 900), isItalic)
            } else {
                val style = when {
                    isBold && isItalic -> Typeface.BOLD_ITALIC
                    isBold -> Typeface.BOLD
                    isItalic -> Typeface.ITALIC
                    else -> Typeface.NORMAL
                }
                Typeface.create(baseFamily, style)
            }
        }
        if (langTag.isNotEmpty()) {
            paint.textLocale = Locale.forLanguageTag(langTag)
        }
        return paint
    }

    internal fun glyphKey(faceKey: String, path: String?, ttcIndex: Int, axes: String): String {
        val face = path ?: faceKey
        return when {
            axes.isNotEmpty() -> "$face#$ttcIndex?$axes"
            path != null || ttcIndex != 0 -> "$face#$ttcIndex"
            else -> faceKey
        }
    }

    internal fun glyphAxes(axes: Array<FontVariationAxis>?, weight: Float, italic: Float): String {
        if (axes.isNullOrEmpty() && weight == NO_OVERRIDE && italic == NO_OVERRIDE) return ""
        return buildString {
            fun axis(tag: String, value: Float) {
                if (isNotEmpty()) append(',')
                append('\'').append(tag).append("' ").append(value)
            }
            for (base in axes.orEmpty()) {
                if (base.tag == "wght" && weight != NO_OVERRIDE) continue
                if (base.tag == "ital" && italic != NO_OVERRIDE) continue
                axis(base.tag, base.styleValue)
            }
            if (weight != NO_OVERRIDE) axis("wght", weight)
            if (italic != NO_OVERRIDE) axis("ital", italic)
        }
    }

    /**
     * Shapes `context[targetStart .. targetStart + targetLen]` in context and
     * packs the result into the little-endian wire format read by
     * `exact_text_android::decode_packed_run`.
     */
    fun shapeRun(
        context: String,
        targetStart: Int,
        targetLen: Int,
        faceKey: String,
        sizePx: Float,
        weight: Int,
        isRtl: Boolean,
        langTag: String,
        spaced: Boolean,
    ): ByteArray {
        val safeStart = targetStart.coerceIn(0, context.length)
        val safeLen = targetLen.coerceIn(0, context.length - safeStart)
        val paint = makePaint(faceKey, sizePx * scale, weight, langTag)
        paint.fontFeatureSettings = letterFeatures(tabularNums = false, spaced)
        val faces = ArrayList<String>()
        val faceIds = HashMap<String, Int>()
        fun internFace(key: String): Int {
            return faceIds.getOrPut(key) {
                val id = faces.size
                faces.add(key)
                id
            }
        }
        fun measure(advances: FloatArray) = paint.getTextRunAdvances(
            context.toCharArray(), safeStart, safeLen, 0, context.length, isRtl, advances, 0,
        )

        if (Build.VERSION.SDK_INT >= 31 && safeLen > 0) {
            val shaped = TextRunShaper.shapeTextRun(
                context,
                safeStart,
                safeLen,
                0,
                context.length,
                0f,
                0f,
                isRtl,
                paint,
            )
            val count = shaped.glyphCount()
            val gIds = IntArray(count)
            val gFaces = IntArray(count)
            val gAdv = FloatArray(count)
            val gXOff = FloatArray(count)
            val gYOff = FloatArray(count)
            val totalAdvance = shaped.advance
            var lastWeight = NO_OVERRIDE
            var lastItalic = NO_OVERRIDE
            for (i in 0 until count) {
                val font = shaped.getFont(i)
                // Android 15 can share a base Font across glyphs with different drawing axes.
                val wght = if (Build.VERSION.SDK_INT >= 35) shaped.getWeightOverride(i) else NO_OVERRIDE
                val ital = if (Build.VERSION.SDK_INT >= 35) shaped.getItalicOverride(i) else NO_OVERRIDE
                if (i > 0 && font === shaped.getFont(i - 1) && wght == lastWeight && ital == lastItalic) {
                    gFaces[i] = gFaces[i - 1]
                } else {
                    val axes = glyphAxes(font.axes, wght, ital)
                    gFaces[i] = internFace(glyphKey(faceKey, font.file?.absolutePath, font.ttcIndex, axes))
                    lastWeight = wght
                    lastItalic = ital
                }
                gIds[i] = shaped.getGlyphId(i)
                gXOff[i] = shaped.getGlyphX(i)
                gYOff[i] = -shaped.getGlyphY(i)
            }
            val gUtf16 = glyphUnits(context, safeStart, safeLen, faces.size, isRtl, gXOff, gAdv, totalAdvance) {
                FloatArray(safeLen).also(::measure)
            }
            return packRun(totalAdvance, faces, gIds, gFaces, gAdv, gXOff, gYOff, gUtf16)
        }

        // Pre-API-31 fallback: per-code-unit advances from `Paint.getTextRunAdvances`.
        val fIdx = internFace(faceKey)
        val advances = FloatArray(safeLen)
        val total = if (safeLen > 0) measure(advances) / scale else 0f
        val gIds = IntArray(safeLen)
        val gFaces = IntArray(safeLen) { fIdx }
        val gXOff = FloatArray(safeLen)
        val gYOff = FloatArray(safeLen)
        val gUtf16 = IntArray(safeLen)
        for (i in 0 until safeLen) {
            val u = safeStart + i
            advances[i] /= scale
            gIds[i] = context[u].code
            gUtf16[i] = u
        }
        return packRun(total, faces, gIds, gFaces, advances, gXOff, gYOff, gUtf16)
    }

    // PositionedGlyphs has no source indices. Paint puts each cluster's advance on
    // its first UTF-16 unit. Walk those spans from the left in either direction
    // and replace the glyph positions in x with offsets from the pen.
    internal fun glyphUnits(
        context: String, start: Int, length: Int, fonts: Int, rtl: Boolean,
        x: FloatArray, advances: FloatArray, total: Float, widths: () -> FloatArray,
    ): IntArray {
        if (x.isEmpty()) return IntArray(0)
        fun unit(i: Int) = if (rtl) length - 1 - i else i
        // Outside ASCII a ligature and a decomposed letter can cancel in the count.
        fun asciiLetter(i: Int) = context[i] in 'A'..'Z' || context[i] in 'a'..'z'
        if (fonts == 1 && x.size == length && (start until start + length).all(::asciiLetter)) {
            var pen = 0f
            return IntArray(length) { i ->
                val right = if (i == x.lastIndex) total else x[i + 1]
                advances[i] = (right - pen).coerceAtLeast(0f)
                x[i] -= pen
                pen += advances[i]
                start + unit(i)
            }
        }

        // A left-to-right run draws the marks of these scripts before their base.
        fun marksLead(i: Int) = when (Character.getDirectionality(context.codePointAt(i))) {
            Character.DIRECTIONALITY_RIGHT_TO_LEFT, Character.DIRECTIONALITY_RIGHT_TO_LEFT_ARABIC -> true
            else -> false
        }

        val measured = widths()
        val offsets = IntArray(x.size)
        // Give the width to the glyph at the cluster origin. A point may come
        // before its base and sit to its right. Its x cannot end the previous cluster.
        fun place(first: Int, end: Int, source: Int, left: Float, right: Float) {
            if (first == end) return
            var base = first
            for (i in first + 1 until end) {
                if (abs(x[i] - left) < abs(x[base] - left)) base = i
            }
            advances[base] = right - left
            for (i in first until end) {
                offsets[i] = source
                x[i] -= if (i <= base) left else right
            }
        }

        var glyph = 0
        var source = start
        var left = 0f
        var edge = 0f
        var previousWidth = 0f
        for (i in measured.indices) {
            val index = unit(i)
            val width = measured[index]
            if (width <= 0f) continue
            if (previousWidth > 0f) {
                val first = glyph
                // Allow half a pixel of rounding and a small left overhang on a leading mark.
                val tolerance = maxOf(0.5f, minOf(previousWidth, width) / 8)
                while (glyph < x.size && x[glyph] < edge - tolerance) glyph++

                // A trailing mark can sit on or past the next edge. In है दी the
                // vowel and the space start there. Keep the last glyph for the space.
                // Before Hebrew or Arabic, a glyph past the edge is the next letter's mark.
                var mark = start + index - 1
                while (!rtl && mark > source && glyph + 1 < x.size && !marksLead(start + index) &&
                    x[glyph + 1] <= maxOf(edge + 0.5f, x[glyph]) &&
                    Character.getType(context[mark]) == Character.NON_SPACING_MARK.toInt()
                ) {
                    glyph++
                    mark--
                }
                if (first < glyph) {
                    val right = if (glyph == x.size) total else minOf(edge, total)
                    place(first, glyph, source, left, right)
                    left = right
                }
            }
            source = start + index
            edge += width
            previousWidth = width
        }
        place(glyph, x.size, source, left, total)
        return offsets
    }

    private fun packRun(
        totalAdvance: Float,
        faces: List<String>,
        gIds: IntArray,
        gFaces: IntArray,
        gAdv: FloatArray,
        gXOff: FloatArray,
        gYOff: FloatArray,
        gUtf16: IntArray,
    ): ByteArray {
        val out = ByteArrayOutputStream(32 + gIds.size * 22)
        val scratch = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN)
        scratch.putFloat(totalAdvance)
        scratch.putInt(faces.size)
        out.write(scratch.array(), 0, 8)
        for (f in faces) {
            val utf8 = f.toByteArray(Charsets.UTF_8)
            scratch.clear()
            scratch.putShort(utf8.size.toShort())
            out.write(scratch.array(), 0, 2)
            out.write(utf8)
        }
        scratch.clear()
        scratch.putInt(gIds.size)
        out.write(scratch.array(), 0, 4)
        for (i in gIds.indices) {
            scratch.clear()
            scratch.putInt(gIds[i])
            scratch.putShort(gFaces[i].toShort())
            scratch.putFloat(gAdv[i])
            scratch.putFloat(gXOff[i])
            scratch.putFloat(gYOff[i])
            scratch.putInt(gUtf16[i])
            out.write(scratch.array(), 0, 22)
        }
        return out.toByteArray()
    }

    /** Returns `[ascent, descent, leading, xHeight]` in pixels (positive magnitudes). */
    fun fontMetrics(faceKey: String, sizePx: Float, weight: Int): FloatArray {
        val paint = makePaint(faceKey, sizePx * scale, weight, "")
        val fm = paint.fontMetrics
        val ascent = (-fm.ascent / scale).coerceAtLeast(0f)
        val descent = (fm.descent / scale).coerceAtLeast(0f)
        val leading = (fm.leading / scale).coerceAtLeast(0f)
        val xHeight = ascent * 0.52f
        return floatArrayOf(ascent, descent, leading, xHeight)
    }

    /** Returns sorted UTF-8 byte boundary offsets from Android ICU `BreakIterator`. */
    fun wordBoundaries(text: String, langTag: String): IntArray {
        val locale = if (langTag.isNotEmpty()) Locale.forLanguageTag(langTag) else Locale.getDefault()
        val iter = BreakIterator.getLineInstance(locale)
        iter.setText(text)
        // Precompute UTF-16 index -> UTF-8 byte offset map.
        val u16ToUtf8 = IntArray(text.length + 1)
        var bytePos = 0
        var i = 0
        while (i < text.length) {
            u16ToUtf8[i] = bytePos
            val cp = text.codePointAt(i)
            val uLen = Character.charCount(cp)
            val bLen = when {
                cp <= 0x7F -> 1
                cp <= 0x7FF -> 2
                cp <= 0xFFFF -> 3
                else -> 4
            }
            if (uLen == 2 && i + 1 < text.length) {
                u16ToUtf8[i + 1] = bytePos
            }
            bytePos += bLen
            i += uLen
        }
        u16ToUtf8[text.length] = bytePos

        val out = ArrayList<Int>()
        var boundary = iter.first()
        while (boundary != BreakIterator.DONE) {
            if (boundary in 0..text.length) {
                out.add(u16ToUtf8[boundary])
            }
            boundary = iter.next()
        }
        return out.toIntArray()
    }
}
