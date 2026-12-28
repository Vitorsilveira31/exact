package exact.android

import android.graphics.Paint
import android.graphics.Typeface
import android.icu.text.BreakIterator
import android.os.Build
import android.text.Layout
import android.text.Spannable
import android.text.SpannableString
import android.text.StaticLayout
import android.text.TextPaint
import android.text.TextUtils
import kotlin.math.ceil
import kotlin.math.roundToInt

object Native {
    @Volatile
    private var loaded = false

    fun ensureLoaded() {
        if (!loaded) {
            synchronized(this) {
                if (!loaded) {
                    System.loadLibrary("exact_android")
                    loaded = true
                }
            }
        }
    }

    @JvmStatic external fun createWithKept(
        planBytes: ByteArray,
        keptBytes: ByteArray?,
        width: Float,
        height: Float,
        font: WindowFont,
        insetTop: Float,
        insetRight: Float,
        insetBottom: Float,
        insetLeft: Float,
        preferences: WindowPreferences,
        measurer: TextMeasurer,
    ): Long
    @JvmStatic external fun takeKept(handle: Long): ByteArray?

    @JvmStatic external fun takeDelta(handle: Long): ByteArray?
    @JvmStatic external fun inFlightSeq(handle: Long): Long
    @JvmStatic external fun hasPendingRevision(handle: Long): Boolean
    @JvmStatic external fun acknowledgeDelta(handle: Long, flightSeq: Long, revision: Long, generation: Int): Boolean
    @JvmStatic external fun refuseDelta(handle: Long, flightSeq: Long, revision: Long, generation: Int): Boolean
    @JvmStatic external fun takeHttpRequests(handle: Long): ByteArray?
    @JvmStatic external fun takeAbortedHttp(handle: Long): ByteArray?
    @JvmStatic external fun viewportCover(handle: Long): Boolean
    @JvmStatic external fun completeHttp(
        handle: Long,
        id: Long,
        status: Int,
        headersFrame: ByteArray,
        body: ByteArray,
        nowMs: Long,
    ): Boolean
    @JvmStatic external fun failHttp(
        handle: Long,
        id: Long,
        kind: Int,
        message: String,
        nowMs: Long,
    ): Boolean
    /** Keep the calling thread on the cores in this bit mask. */
    @JvmStatic external fun runOnCores(mask: Long)
    @JvmStatic external fun press(handle: Long, revision: Long, node: Int, generation: Int, nowMs: Long): Boolean
    @JvmStatic external fun text(handle: Long, revision: Long, node: Int, generation: Int, value: String, secure: Boolean, nowMs: Long): Boolean
    @JvmStatic external fun submit(handle: Long, revision: Long, node: Int, generation: Int, nowMs: Long): Boolean
    @JvmStatic external fun fieldEditQueued(handle: Long, revision: Long, node: Int, generation: Int): Boolean
    @JvmStatic external fun nativeEvent(handle: Long, revision: Long, node: Int, generation: Int, wireKind: Int, value: String, nowMs: Long): Boolean
    @JvmStatic external fun scroll(handle: Long, node: Int, offset: Float, nowMs: Long): Boolean
    @JvmStatic external fun quietInterval(handle: Long, node: Int, out: FloatArray): Boolean
    @JvmStatic external fun back(handle: Long, nowMs: Long, expectedVisit: Long): Boolean
    @JvmStatic external fun resizeWindow(
        handle: Long,
        width: Float,
        height: Float,
        font: WindowFont,
        insetTop: Float,
        insetRight: Float,
        insetBottom: Float,
        insetLeft: Float,
        keyboard: Float,
        nowMs: Long,
    ): Float
    @JvmStatic external fun setDark(handle: Long, dark: Boolean): Boolean
    @JvmStatic external fun invalidateTier2Env(handle: Long): Long
    @JvmStatic external fun setSurfaceRecord(handle: Long, name: String, json: String): Boolean
    @JvmStatic external fun takeSurfaceMessage(handle: Long): Array<String>?
    @JvmStatic external fun nextDeadline(handle: Long, out3: DoubleArray): Long
    @JvmStatic external fun presentFrames(handle: Long, intervalMs: Double)
    @JvmStatic external fun wakeDeadline(handle: Long, token: Long, loaderNowMs: Long): Int
    @JvmStatic external fun lastError(handle: Long): String
    @JvmStatic external fun destroy(handle: Long)

    @JvmStatic external fun gestureCreate(scaledTouchSlopDp: Double): Long
    @JvmStatic external fun gestureDestroy(handle: Long)
    @JvmStatic external fun gestureRegisterDsl(handle: Long, nodeId: Long, dsl: String, heightHandle: Boolean): Int
    @JvmStatic external fun gestureRetune(handle: Long, nodeId: Long, from: String, to: String): Boolean
    @JvmStatic external fun gestureMeasure(handle: Long, nodeId: Long, width: Double)
    @JvmStatic external fun gestureSetBoxStyle(
        handle: Long, nodeId: Long, propCode: Int, x: Double, y: Double, z: Double, w: Double,
        width: Double, height: Double, curve: Int, duration: Double,
        delay: Double, p1: Double, p2: Double, p3: Double, p4: Double, nowS: Double,
    ): Boolean
    @JvmStatic external fun gestureScrollArbitration(handle: Long, gestureId: Int, scrollerAxes: Int): Int
    @JvmStatic external fun gestureStepPointer(
        handle: Long,
        pointerId: Int,
        phase: Int,
        x: Double,
        y: Double,
        timeS: Double,
        leadingEdge: Double,
        trailingEdge: Double,
        hitNodes: LongArray,
        still: Boolean,
    ): Int
    @JvmStatic external fun gestureAdvance(handle: Long, nowS: Double, still: Boolean): Int
    @JvmStatic external fun gestureNextDeadline(handle: Long): Double
    @JvmStatic external fun gestureUnregister(handle: Long, nodeId: Long, replacing: Boolean)
    @JvmStatic external fun gestureSampleTransform(handle: Long, nodeId: Long, nowS: Double, out9: DoubleArray): Boolean
    @JvmStatic external fun gestureHandoffBounds(handle: Long, nodeId: Long, out2: DoubleArray): Boolean
    @JvmStatic external fun gestureTakeHaptics(handle: Long): IntArray?
    @JvmStatic external fun gestureTakeCommits(handle: Long): Array<String>?
    @JvmStatic external fun gestureSetStill(handle: Long, still: Boolean)
    @JvmStatic external fun gestureSetClocks(handle: Long, nodeId: Long, rows: DoubleArray?, nowS: Double): Boolean
    @JvmStatic external fun gestureObserveStyle(
        handle: Long, nodeId: Long, propCode: Int, x: Double, y: Double, z: Double, w: Double,
        width: Double, height: Double, nowS: Double,
    ): Boolean
    @JvmStatic external fun gestureSyncReorder(handle: Long, data: ByteArray, nowS: Double): Boolean
    @JvmStatic external fun gestureReorderStepPointer(
        handle: Long,
        pointerId: Int,
        phase: Int,
        rootX: Double,
        rootY: Double,
        timeS: Double,
        hitNodes: LongArray,
    ): Int
    @JvmStatic external fun gestureReorderStepScroll(handle: Long, listNode: Long, scrollY: Double, nowS: Double): Boolean
    @JvmStatic external fun gestureReorderRejectHold(handle: Long, nowS: Double)
    @JvmStatic external fun gestureReorderCancel(handle: Long, nowS: Double)
    @JvmStatic external fun gestureReorderAutoscroll(handle: Long, out3: DoubleArray): Boolean
    @JvmStatic external fun gestureReorderLifted(handle: Long, nowS: Double, outNodes4: LongArray, outVals9: DoubleArray): Boolean
    @JvmStatic external fun gestureReorderSiblingOffsets(handle: Long, nowS: Double): DoubleArray?
    @JvmStatic external fun gestureReorderActions(handle: Long, handleNode: Long): Array<String>?
    @JvmStatic external fun gestureReorderStepAction(handle: Long, handleNode: Long, kind: Int, targetListNode: Long, nowS: Double): Boolean

    // Multi-window ExactApp, NavSnapshot, WindowIntent, auth-fence, and foldable hinge bindings (LLP 1212.003 D3).
    @JvmStatic external fun appCreate(planBytes: ByteArray): Long
    @JvmStatic external fun appDestroy(appHandle: Long)
    @JvmStatic external fun appFindWindowByTarget(appHandle: Long, target: String): Long
    @JvmStatic external fun appAuthEpoch(appHandle: Long): Long
    @JvmStatic external fun createInApp(
        appHandle: Long,
        sessionId: Long,
        isPrimary: Boolean,
        rooted: Boolean,
        initialUrl: String,
        savedNav: ByteArray?,
        keptBytes: ByteArray?,
        width: Float,
        height: Float,
        font: WindowFont,
        insetTop: Float,
        insetRight: Float,
        insetBottom: Float,
        insetLeft: Float,
        preferences: WindowPreferences,
        measurer: TextMeasurer,
        waker: AuthFenceWaker,
    ): Long
    @JvmStatic external fun open(handle: Long, url: String, nowMs: Long): Boolean
    @JvmStatic external fun exportNav(handle: Long): ByteArray?
    @JvmStatic external fun restoreNav(handle: Long, bytes: ByteArray): Boolean
    @JvmStatic external fun syncAuthFence(handle: Long, loaderNowMs: Long): Boolean
    @JvmStatic external fun takeWindowIntents(handle: Long): Array<String>?
    @JvmStatic external fun setFoldGeometry(
        handle: Long,
        dualScreen: Boolean,
        horizontal: Boolean,
        hingeXDp: Int,
        hingeWDp: Int,
        hingeYDp: Int,
        hingeHDp: Int,
    )
}

/**
 * Callback target held behind a JNI GlobalRef inside `WindowWaker` for lock-free in-process
 * cross-window `auth-fence` wakes (`LLP 1212.003` D3).
 */
interface AuthFenceWaker {
    fun onAuthFenceWake()
}

internal inline fun plainLineWidth(
    text: String,
    buffer: CharArray,
    full: (String) -> Float,
    advance: (CharArray, Int) -> Float,
): Float {
    if (text.isEmpty() || text.length > buffer.size) return full(text)
    for (i in text.indices) {
        val c = text[i]
        if (c !in ' '..'~') return full(text)
        buffer[i] = c
    }
    // Keep kerning and ligatures across the whole left-to-right run.
    // Round once in pixels, as measureText does, before testing the wrap.
    return ceil(advance(buffer, text.length))
}

/**
 * The size for a font's `opsz` axis. Only a font of the app gets one, so a generic family keeps one typeface for
 * every size. In whole pixels, a size that a page animates makes few typefaces.
 */
internal fun opticalSize(fontFamily: Int, size: Float): Int = if (fontFamily >= 8) size.roundToInt() else 0

internal fun typefaceKey(fontFamily: Int, weight: Int, italic: Boolean, opticalSize: Int = 0): Long {
    return (opticalSize.toLong() shl 32) or
        ((fontFamily.toLong() and 0xFFFFL) shl 16) or
        ((weight.toLong() and 0x7FFFL) shl 1) or
        (if (italic) 1L else 0L)
}

internal inline fun SceneNode.syncFieldTypeface(previous: Long, apply: (Int, Int, Boolean) -> Unit): Long {
    val weight = if (fontWeight > 0) fontWeight else 400
    val key = typefaceKey(fontFamily, weight, italic, opticalSize(fontFamily, fieldFontSize))
    if (previous != key) apply(fontFamily, weight, italic)
    return key
}

/**
 * Synchronous Android text measurer called from the owner thread during layout.
 * Caches Typeface and TextPaint instances per session so repeated measurements avoid allocation.
 */
open class TextMeasurer(
    @JvmField internal val density: Float,
    @JvmField internal val fonts: ExactFontRegistry? = null,
    @JvmField val tier2Shaper: Any? = null,
) : LanguageMeasurer() {
    // Separate caches per thread: owner thread calls measure()/paintFor(); UI thread calls drawPaintFor().
    private val typefaces = HashMap<Long, Typeface>(16)
    private class MeasuredPaint(val key: Long, val spacing: Float, val paint: LabelPaint) {
        val metrics = paint.fontMetrics
    }

    private val paints = HashMap<Long, MeasuredPaint>(32)
    private var lastPaint: MeasuredPaint? = null
    private val lineBreaks by lazy { BreakIterator.getLineInstance() }
    private val shortLine = CharArray(64)
    private val drawTypefaces = HashMap<Long, Typeface>(16)
    private val drawPaints = HashMap<Long, LabelPaint>(64)

    private fun typefaceFor(
        cache: HashMap<Long, Typeface>, fontFamily: Int, weight: Int, italic: Boolean, size: Float,
    ): Typeface {
        val clamped = weight.coerceIn(100, 900)
        val optical = opticalSize(fontFamily, size)
        val key = typefaceKey(fontFamily, clamped, italic, optical)
        return cache.getOrPut(key) {
            fonts?.resolveTypeface(fontFamily, clamped, italic, optical)
                ?: Typeface.create(Typeface.SANS_SERIF, clamped, italic)
        }
    }

    // Size, family, weight and flags fill the key. Check spacing and draw colour on a hash hit.
    private fun paintKey(
        size: Float, weight: Int, fontFamily: Int, italic: Boolean, tabularNums: Boolean, spacing: Float,
    ): Long {
        return (size.toRawBits().toLong() shl 32) xor
            ((fontFamily.toLong() and 0xFFFFL) shl 16) xor
            ((weight and 0x3FFF).toLong() shl 2) xor
            (if (italic) 2L else 0L) xor
            (if (tabularNums) 1L else 0L) xor
            spacing.toRawBits().toLong()
    }

    private fun newPaint(size: Float, face: Typeface, tabularNums: Boolean, spacing: Float) =
        LabelPaint(TextPaint.ANTI_ALIAS_FLAG).also {
            it.textSize = size * density
            it.typeface = face
            it.fontFeatureSettings = letterFeatures(tabularNums, spacing != 0f)
            if (spacing != 0f) it.letterSpacing = spacing
            if (TEXT_LANGUAGE) speak(it)
        }

    fun paintFor(
        fontSizeDp: Float,
        fontWeight: Int,
        fontFamily: Int,
        italic: Boolean,
        tabularNums: Boolean,
        spacingDp: Float,
    ): LabelPaint = measuredPaint(fontSizeDp, fontWeight, fontFamily, italic, tabularNums, spacingDp).paint

    private fun measuredPaint(
        fontSizeDp: Float,
        fontWeight: Int,
        fontFamily: Int,
        italic: Boolean,
        tabularNums: Boolean,
        spacingDp: Float,
    ): MeasuredPaint {
        val size = if (fontSizeDp > 0f) fontSizeDp else 14f
        val weight = if (fontWeight > 0) fontWeight else 400
        val spacing = spacingDp / size
        val key = paintKey(size, weight, fontFamily, italic, tabularNums, spacing)
        lastPaint?.let { if (it.key == key && it.spacing == spacing) return it }
        val entry = paints[key]?.takeIf { it.spacing == spacing } ?: run {
            val face = typefaceFor(typefaces, fontFamily, weight, italic, size)
            val paint = newPaint(size, face, tabularNums, spacing)
            MeasuredPaint(key, spacing, paint).also { paints[key] = it }
        }
        lastPaint = entry
        return entry
    }

    fun drawPaintFor(node: SceneNode, argb: Int): LabelPaint {
        if (TEXT_LANGUAGE) {
            val measurer = inLanguage(node.language)
            if (measurer !== this) return measurer.drawPaintFor(node, argb)
        }
        val size = if (node.fontSize > 0f) node.fontSize else 14f
        val weight = if (node.fontWeight > 0) node.fontWeight else 400
        val spacing = node.letterSpacing / size
        var baseKey = paintKey(size, weight, node.fontFamily, node.italic, node.tabularNums, spacing)
        // Bits 14 and 15 are free above the ten-bit weight and the two font flags.
        if (TEXT_DECORATION) baseKey = baseKey xor ((node.textFlags and 12).toLong() shl 12)
        val fullKey = baseKey xor (argb.toLong() * 0x9E3779B97F4A7C15UL.toLong())
        drawPaints[fullKey]?.let { if (it.color == argb && it.letterSpacing == spacing) return it }
        val face = typefaceFor(drawTypefaces, node.fontFamily, weight, node.italic, size)
        val created = newPaint(size, face, node.tabularNums, spacing)
        if (TEXT_DECORATION) {
            created.isUnderlineText = node.textFlags and 4 != 0
            created.isStrikeThruText = node.textFlags and 8 != 0
        }
        created.color = argb
        // A colour that a person slides through its range leaves a paint at every step. A layout keeps its own.
        if (MAX_DIAL_PAINTS > 0 && drawPaints.size == MAX_DIAL_PAINTS) drawPaints.clear()
        drawPaints[fullKey] = created
        return created
    }

    @Suppress("unused")
    fun measure(
        text: String,
        fontSize: Float,
        fontWeight: Int,
        fontFamily: Int,
        italic: Boolean,
        lineHeight: Float,
        spacingDp: Float,
        tabularNums: Boolean,
        maxWidth: Float,
        maxLines: Int,
        out: FloatArray,
    ) {
        val entry = measuredPaint(fontSize, fontWeight, fontFamily, italic, tabularNums, spacingDp)
        val paint = entry.paint
        val line = lineOf(lineHeight)
        val grows = line == 0f && paint.growsFor(text, fontFamily)
        val pitch = if (FONT_LINES && line == 0f && !grows) paint.normalLine(density) else line
        val width = offerPx(maxWidth, text, paint)
        if (text.indexOf('\n') < 0) {
            // From API 35 a line has no letter spacing at its two ends. Only measureText leaves it out, as drawing does.
            val natural = if (spacingDp != 0f) paint.measureText(text) else {
                plainLineWidth(text, shortLine, paint::measureText) { chars, n ->
                    paint.getRunAdvance(chars, 0, n, 0, n, false, n)
                }
            }
            if (natural <= width && !grows) {
                val fm = entry.metrics
                singleLineMetrics(natural, fm.ascent, fm.descent, pitch, density, out)
                if (TEXT_BOX && maxLines < 0) {
                    out[1] = (-fm.ascent + lineLeadingShiftPx(fm.ascent, fm.descent, pitch * density)) / density
                    out[2] = out[1]
                }
                return
            }
        }
        measureLines(text, paint, width, pitch, maxLines, out, hang = isMinContent(maxWidth), room = lineRoom(lineHeight))
    }

    protected fun offerPx(maxWidth: Float, text: CharSequence, paint: TextPaint): Int = when {
        isMinContent(maxWidth) -> longestWordPx(text, paint)
        maxWidth.isFinite() && maxWidth <= 1e6f -> ceil(maxWidth.coerceAtLeast(0f) * density).toInt()
        else -> Int.MAX_VALUE
    }

    /** The narrowest line in which StaticLayout breaks no word. In a narrower one it breaks between any two letters. */
    private fun longestWordPx(text: CharSequence, paint: TextPaint): Int {
        if (!TEXT_LANGUAGE) lineBreaks.setText(text)
        var widest = 0f
        var start = 0
        var end = if (TEXT_LANGUAGE) breakAfter(text, paint, 0) else lineBreaks.next()
        while (end != BreakIterator.DONE) {
            // After other text StaticLayout moves a whole URL to the next line, and keeps its scheme with its host.
            if (end == text.length || text[end - 1] !in HYPHENS && !text.startsWith("//", end - 2)) {
                val ink = (end downTo start + 1).firstOrNull { !Character.isWhitespace(text[it - 1]) } ?: start
                widest = maxOf(widest, Layout.getDesiredWidth(text, start, ink, paint))
                start = end
            }
            end = if (TEXT_LANGUAGE) breakAfter(text, paint, end) else lineBreaks.next()
        }
        return ceil(widest).toInt()
    }

    internal fun layout(
        text: CharSequence, paint: TextPaint, widthPx: Int, lineHeight: Float, maxLines: Int,
        align: Layout.Alignment = Layout.Alignment.ALIGN_NORMAL, ellipsize: Boolean = maxLines > 0,
        cut: TextUtils.TruncateAt = TextUtils.TruncateAt.END, room: Float = 0f, wraps: Boolean = true,
    ): StaticLayout {
        val natural = lineHeight == 0f
        val lines = if (FONT_LINES && natural && text is String && paint.hasLineGap) SpannableString(text) else text
        if ((FONT_LINES || INLINE_PARAGRAPHS) && natural && lines is Spannable) {
            // An ellipsis puts all of the text that is left in the last line. Only the words that wrap into it
            // make its height. A line that cannot wrap counts all of its text.
            val cuts = wraps && ellipsize && maxLines > 0 && widthPx < Int.MAX_VALUE
            fun whole(height: Float) = layout(text, paint, widthPx, height, maxLines, align, ellipsize = false)
            val placed = placeLines(lines, paint, density) {
                if (!cuts) return@placeLines text.length
                val shown = whole(-1f)
                shown.getLineEnd(minOf(maxLines, shown.lineCount) - 1)
            }
            if (!placed && cuts && lines.mixesHeights(paint)) lines.keepLastLine(whole(0f), maxLines - 1)
        }
        val builder = StaticLayout.Builder.obtain(lines, 0, lines.length, paint, widthPx.coerceAtLeast(1))
            .setAlignment(align)
            .setIncludePad(false)
            .setUseLineSpacingFromFallbacks(natural)
        if (maxLines > 0) {
            builder.setMaxLines(maxLines)
            if (ellipsize) builder.setEllipsize(cut)
        }
        var spacing = if (LINE_ROOM) roomPx(room, density) else 0
        if (lineHeight.isFinite() && lineHeight > 0f) {
            val pitch = (lineHeight * density).roundToInt()
            val advance = paint.layoutAdvancePx(pitch)
            if (advance > 0) spacing += pitch - advance
        }
        if (spacing != 0) builder.setLineSpacing(spacing.toFloat(), 1f)
        return builder.build()
    }

    protected fun measureLines(
        content: CharSequence, paint: TextPaint, widthPx: Int, lineHeight: Float, maxLines: Int, out: FloatArray,
        hang: Boolean = false, room: Float = 0f,
    ) {
        val fm = paint.fontMetrics
        // JNI uses the sign bit of the line limit to request an alphabetic end edge.
        val limit = if (TEXT_BOX) maxLines and Int.MAX_VALUE else maxLines
        val layout = layout(content, paint, widthPx, lineHeight, limit, room = room)
        var widest = 0f
        for (i in 0 until layout.lineCount) {
            widest = maxOf(widest, if (hang) layout.getLineMax(i) else layout.getLineWidth(i))
        }
        val rooms = if (LINE_ROOM) (layout.lineCount - 1).coerceAtLeast(0) else 0
        val firstBaseline = if (layout.lineCount > 0) layout.getLineBaseline(0) else 0
        multilineMetrics(
            widest,
            layout.height - rooms * roomPx(room, density),
            layout.spacingAdd - roomPx(room, density),
            layout.lineCount,
            firstBaseline,
            fm.ascent,
            fm.descent,
            lineHeight,
            content is android.text.Spanned,
            density,
            out,
        )
        if (FONT_LINES && lineHeight == 0f) layout.placedLines()?.let {
            out[1] = it.bottom.toFloat()
            out[2] = it.baseline.toFloat()
        }
        if (TEXT_BOX && maxLines < 0 && layout.lineCount > 0) {
            // A paragraph of several runs draws without the shift.
            val shift = if (content is android.text.Spanned) 0f else lineLeadingShiftPx(fm.ascent, fm.descent, lineHeight * density)
            out[1] = (layout.getLineBaseline(layout.lineCount - 1) + shift) / density
            out[2] = clampBaseline((firstBaseline + shift) / density, out[1])
        } else if (LINE_ROOM) {
            out[1] += rooms * room
        }
    }
}

/** The core asks for min-content as negative zero. */
internal fun isMinContent(maxWidth: Float) = maxWidth.toRawBits() == Int.MIN_VALUE

/** StaticLayout takes the break after one of these for hyphenation, which is off. */
private const val HYPHENS = "-\u00AD\u058A\u05BE\u1400\u2010\u2013\u2027\u2E17\u2E40"

/** The whole pixels of [room]. Rounding up would push the last line out of a box with the exact room. */
internal fun roomPx(room: Float, density: Float): Int = (room * density).toInt()

/**
 * Whether a line of [text] is higher than the font of this paint, because another font has some of its glyphs.
 * Before Android 13 only a layout knows. The system sans face covers Latin-1 and common punctuation,
 * and a font with its own line gap keeps its own height on those releases.
 */
internal fun LabelPaint.growsFor(text: String, family: Int): Boolean {
    if (text.all { it <= '~' }) return false
    if (Build.VERSION.SDK_INT >= 33) return tallGlyphs(text, 0, text.length) != null
    if (FONT_LINES && hasLineGap) return false
    return family != 0 || text.any { it > '\u00ff' && it !in '\u2010'..'\u201f' }
}

/** The ascent and descent that glyphs of other fonts need in a range of [text], if one is taller than the font's own. */
internal fun Paint.tallGlyphs(text: CharSequence, start: Int, end: Int): Paint.FontMetricsInt? {
    if (Build.VERSION.SDK_INT < 33 || (start until end).all { text[it] <= '~' }) return null
    val own = fontMetricsInt
    val all = Paint.FontMetricsInt()
    getFontMetricsInt(text, start, end - start, start, end - start, false, all)
    return all.takeIf { it.ascent < own.ascent || it.descent > own.descent }
}

internal fun TextPaint.layoutAdvancePx(pitch: Int): Int {
    val metrics = Paint.FontMetricsInt()
    val withGap = getFontMetricsInt(metrics)
    val advance = metrics.descent - metrics.ascent
    // Android omits the gap between baselines. Preserve the existing negative spacing for tight lines.
    return if (pitch < advance) withGap else advance
}

internal fun clampBaseline(baseline: Float, height: Float): Float {
    if (!baseline.isFinite() || !height.isFinite() || height <= 0f || baseline <= 0f) return 0f
    return if (baseline < height) baseline else height
}

internal fun lineLeadingShiftPx(ascentPx: Float, descentPx: Float, targetLinePx: Float): Float {
    val naturalPx = descentPx - ascentPx
    if (!naturalPx.isFinite() || !targetLinePx.isFinite() || naturalPx <= 0f || targetLinePx <= 0f) return 0f
    return (targetLinePx - naturalPx) * 0.5f
}

internal fun singleLineMetrics(
    naturalWidthPx: Float,
    ascentPx: Float,
    descentPx: Float,
    lineHeight: Float,
    density: Float,
    out: FloatArray,
) {
    val scale = if (density.isFinite() && density > 0f) density else 1f
    val explicit = lineHeight.isFinite() && lineHeight > 0f
    val height = if (explicit) {
        ceil(lineHeight)
    } else {
        ceil(((descentPx - ascentPx) / scale).coerceAtLeast(0f))
    }
    val baselinePx = if (explicit) {
        -ascentPx + lineLeadingShiftPx(ascentPx, descentPx, lineHeight * scale)
    } else {
        -ascentPx
    }
    out[0] = ceil((naturalWidthPx / scale).coerceAtLeast(0f))
    out[1] = height
    out[2] = clampBaseline(baselinePx / scale, height)
}

internal fun multilineMetrics(
    widestPx: Float,
    layoutHeightPx: Int,
    spacingAddPx: Float,
    lines: Int,
    firstBaselinePx: Int,
    ascentPx: Float,
    descentPx: Float,
    lineHeight: Float,
    styled: Boolean,
    density: Float,
    out: FloatArray,
) {
    val scale = if (density.isFinite() && density > 0f) density else 1f
    val explicit = lineHeight.isFinite() && lineHeight > 0f
    val targetLinePx = if (explicit) lineHeight * scale else descentPx - ascentPx
    val heightPx = paragraphHeight(layoutHeightPx, lines, targetLinePx, explicit, styled)
    val height = if (explicit && !styled) {
        val requested = ceil(lines * lineHeight)
        // Each advance rounds independently. Extend only a frame that falls short in pixels.
        if (lines > 1 && spacingAddPx >= 0f && (requested * scale).roundToInt() < layoutHeightPx) {
            layoutHeightPx / scale
        } else requested
    } else {
        ceil((heightPx / scale).coerceAtLeast(0f))
    }
    val shiftPx = if (explicit && !styled) lineLeadingShiftPx(ascentPx, descentPx, targetLinePx) else 0f
    val rawBaselinePx = if (lines > 0) firstBaselinePx.toFloat() + shiftPx else 0f
    out[0] = ceil((widestPx / scale).coerceAtLeast(0f))
    out[1] = height
    out[2] = clampBaseline(rawBaselinePx / scale, height)
}

internal fun paragraphHeight(
    layoutPx: Int, lines: Int, targetPx: Float, explicit: Boolean, styled: Boolean,
): Float {
    if (!explicit) return layoutPx.toFloat()
    val requested = lines * targetPx
    // StaticLayout includes the ascent and descent of every span, including later runs.
    return if (styled) maxOf(requested, layoutPx.toFloat()) else requested
}
