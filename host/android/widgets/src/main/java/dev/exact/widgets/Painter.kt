package dev.exact.widgets

import android.annotation.TargetApi
import android.content.Context
import android.content.res.Configuration
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.DashPathEffect
import android.graphics.ImageDecoder
import android.graphics.LinearGradient
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PorterDuff
import android.graphics.PorterDuffColorFilter
import android.graphics.RadialGradient
import android.graphics.RectF
import android.graphics.Shader
import android.graphics.SweepGradient
import android.graphics.Typeface
import android.text.Layout
import android.text.SpannableString
import android.text.Spanned
import android.text.StaticLayout
import android.text.TextDirectionHeuristics
import android.text.TextPaint
import android.text.style.ForegroundColorSpan
import android.text.style.RelativeSizeSpan
import android.text.style.StrikethroughSpan
import android.text.style.TextAppearanceSpan
import android.text.style.TypefaceSpan
import android.text.style.UnderlineSpan
import java.io.File
import java.nio.file.Files
import kotlin.math.ceil
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt

/**
 * Software `Canvas` painter for widget snapshot primitives that `RemoteViews` cannot express natively (LLP 1126.003):
 *
 * - Single-colour geometry (rounded/dashed/dotted borders, elliptical/shaped fills, `symbol:` paths, circular progress
 *   rings, single-colour custom-font text) renders as a white (`#FFFFFFFF`) alpha-mask `Bitmap`, tinted live by the
 *   launcher via `setImageTintList` so Material You dynamic colours and dark mode update without waking `:widgets`.
 * - Multi-colour geometry (CSS linear/radial/conic gradients, multi-colour borders, multi-colour mid-word or RTL text,
 *   composited opacity/clip-path subtrees) renders light and dark `Bitmap`s (or one bitmap when scheme-invariant),
 *   delivered via `RemoteViews.setIcon(..., light, dark)` so the launcher switches dark mode automatically.
 */
@TargetApi(31)
internal class Painter(
    private val context: Context,
    private val roles: IntArray,
    val scale: Float,
    private val appId: String? = null,
    private val assetRoots: List<File> = emptyList(),
    private val budget: Budget = Budget(),
) {
    /** Shared bitmap memory accumulator across all size variants of one widget update pass. */
    internal class Budget(val maxBytes: Long = MAX_RENDER_BYTES) {
        var totalBytes: Long = 0L
            private set
        private val created = ArrayList<Bitmap>()

        fun record(bmp: Bitmap) {
            totalBytes += bmp.allocationByteCount.toLong()
            created.add(bmp)
        }

        fun remaining(): Long = (maxBytes - totalBytes).coerceAtLeast(MIN_BITMAP_BYTES)

        fun recycleAll() {
            for (bmp in created) if (!bmp.isRecycled) bmp.recycle()
            created.clear()
        }
    }

    /** One bitmap when light and dark match, or a light/dark pair for `RemoteViews.setIcon`. */
    internal class DualBitmap(val light: Bitmap, val dark: Bitmap?)

    /** A bitmap-rendered text line positioned relative to its node box in dp. */
    internal class RenderedLine(
        val bitmaps: DualBitmap,
        val maskColor: Color?,
        val x: Float,
        val y: Float,
        val width: Float,
        val height: Float,
    )

    private val lightContext: Context by lazy { themed(false) }
    private val darkContext: Context by lazy { themed(true) }
    private val typefaces = HashMap<String, Typeface?>()

    private fun themed(dark: Boolean): Context {
        val cfg = Configuration(context.resources.configuration)
        cfg.uiMode = (cfg.uiMode and Configuration.UI_MODE_NIGHT_MASK.inv()) or
            if (dark) Configuration.UI_MODE_NIGHT_YES else Configuration.UI_MODE_NIGHT_NO
        return context.createConfigurationContext(cfg)
    }

    /** Resolve [c] to an ARGB int in [dark] scheme with optional layer [extraAlpha]. */
    fun resolveColor(c: Color, dark: Boolean, extraAlpha: Float = 1f): Int {
        val base = if (c.role != null && c.role in roles.indices) {
            val ctx = if (dark) darkContext else lightContext
            ctx.getColorStateList(roles[c.role]).defaultColor
        } else {
            if (dark) c.dark else c.light
        }
        val roleAlpha = if (c.role != null) c.alpha / 100f else 1f
        val alpha = ((base ushr 24) * roleAlpha * extraAlpha).roundToInt().coerceIn(0, 255)
        return (base and 0x00FFFFFF) or (alpha shl 24)
    }

    private fun bitmap(widthDp: Float, heightDp: Float, maxScale: Float = scale, draw: (Canvas) -> Unit): Bitmap? {
        if (!widthDp.isFinite() || !heightDp.isFinite() || widthDp <= 0f || heightDp <= 0f) return null
        val effectiveScale = min(scale, maxScale).coerceAtLeast(0.5f)
        val rawW = ceil(widthDp * effectiveScale).toInt().coerceAtLeast(1)
        val rawH = ceil(heightDp * effectiveScale).toInt().coerceAtLeast(1)
        var shrink = min(1f, min(MAX_DIM.toFloat() / rawW, MAX_DIM.toFloat() / rawH))
        val remaining = budget.remaining()
        val estBytes = (rawW * shrink).roundToInt().toLong() * (rawH * shrink).roundToInt().toLong() * 4L
        if (estBytes > remaining && estBytes > 0L) {
            shrink *= kotlin.math.sqrt(remaining.toDouble() / estBytes.toDouble()).toFloat()
        }
        val w = (rawW * shrink).roundToInt().coerceAtLeast(1)
        val h = (rawH * shrink).roundToInt().coerceAtLeast(1)
        val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
        budget.record(bmp)
        val canvas = Canvas(bmp)
        canvas.scale(w / widthDp, h / heightDp)
        draw(canvas)
        return bmp
    }

    private fun dual(widthDp: Float, heightDp: Float, schemeAware: Boolean, maxScale: Float = scale, draw: (Canvas, Boolean) -> Unit): DualBitmap? {
        val light = bitmap(widthDp, heightDp, maxScale) { draw(it, false) } ?: return null
        val dark = if (schemeAware) bitmap(widthDp, heightDp, maxScale) { draw(it, true) } else null
        return DualBitmap(light, dark)
    }

    // -------------------------------------------------------------------------
    // Geometry & Shapes
    // -------------------------------------------------------------------------

    fun shapePath(width: Float, height: Float, radii: List<Radius>, outline: List<PathCmd>?): Path {
        if (!outline.isNullOrEmpty()) return buildPath(outline)
        return roundedRectPath(0f, 0f, width, height, radii)
    }

    fun buildPath(ops: List<PathCmd>): Path {
        val p = Path()
        for (cmd in ops) {
            val a = cmd.args
            when (cmd.op) {
                'M' -> if (a.size >= 2) p.moveTo(a[0], a[1])
                'L' -> if (a.size >= 2) p.lineTo(a[0], a[1])
                'C' -> if (a.size >= 6) p.cubicTo(a[0], a[1], a[2], a[3], a[4], a[5])
                'Z' -> p.close()
            }
        }
        return p
    }

    fun roundedRectPath(x: Float, y: Float, w: Float, h: Float, radii: List<Radius>): Path {
        val p = Path()
        if (w <= 0f || h <= 0f) return p
        val r = reduced(radii, w, h)
        val tl = r[0]; val tr = r[1]; val br = r[2]; val bl = r[3]
        val right = x + w
        val bottom = y + h
        p.moveTo(x + tl.rx, y)
        p.lineTo(right - tr.rx, y)
        p.cubicTo(right - tr.rx * (1f - K), y, right, y + tr.ry * (1f - K), right, y + tr.ry)
        p.lineTo(right, bottom - br.ry)
        p.cubicTo(right, bottom - br.ry * (1f - K), right - br.rx * (1f - K), bottom, right - br.rx, bottom)
        p.lineTo(x + bl.rx, bottom)
        p.cubicTo(x + bl.rx * (1f - K), bottom, x, bottom - bl.ry * (1f - K), x, bottom - bl.ry)
        p.lineTo(x, y + tl.ry)
        p.cubicTo(x, y + tl.ry * (1f - K), x + tl.rx * (1f - K), y, x + tl.rx, y)
        p.close()
        return p
    }

    private fun reduced(radii: List<Radius>, w: Float, h: Float): List<Radius> {
        if (radii.size != 4) return List(4) { Radius(0f, 0f) }
        val sums = floatArrayOf(
            radii[0].rx + radii[1].rx,
            radii[3].rx + radii[2].rx,
            radii[0].ry + radii[3].ry,
            radii[1].ry + radii[2].ry,
        )
        val edges = floatArrayOf(w, w, h, h)
        var factor = 1f
        for (i in 0 until 4) {
            if (sums[i] > 0f) factor = min(factor, max(0f, edges[i]) / sums[i])
        }
        return radii.map { Radius(max(0f, it.rx * factor), max(0f, it.ry * factor)) }
    }

    private fun applyClipPath(canvas: Canvas, clip: ClipPath?): Boolean {
        if (clip == null) return true
        if (clip.empty || clip.ops.isEmpty()) return false
        val path = buildPath(clip.ops)
        path.fillType = if (clip.evenOdd) Path.FillType.EVEN_ODD else Path.FillType.WINDING
        canvas.clipPath(path)
        return true
    }

    // -------------------------------------------------------------------------
    // Box Fills, Gradients & Borders
    // -------------------------------------------------------------------------

    /** White alpha-mask for a single-colour box fill with elliptical/shaped corners or clip-path. */
    fun renderSolidMask(node: Node): Bitmap? = bitmap(node.width, node.height) { canvas ->
        if (!applyClipPath(canvas, node.clipPath)) return@bitmap
        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = android.graphics.Color.WHITE
            style = Paint.Style.FILL
        }
        canvas.drawPath(shapePath(node.width, node.height, node.cornerRadii(), node.outline), paint)
    }

    /** Multi-layer CSS background (optional base colour + gradients) clipped to shape & clip-path. */
    fun renderBackground(
        width: Float,
        height: Float,
        background: Color?,
        gradients: List<GradientLayer>,
        radii: List<Radius>,
        outline: List<PathCmd>?,
        clipPath: ClipPath?,
        alpha: Float,
        offsetX: Float = 0f,
        offsetY: Float = 0f,
    ): DualBitmap? {
        val schemeAware = background?.isSchemeAware() == true || gradients.any { it.isSchemeAware() }
        // Smooth gradients need less pixel density than crisp text/icons; capping keeps multi-size RemoteViews lean.
        val fillScale = if (gradients.isNotEmpty() && clipPath == null && outline == null) GRADIENT_MAX_SCALE else scale
        return dual(width, height, schemeAware, fillScale) { canvas, dark ->
            drawBackground(canvas, width, height, background, gradients, radii, outline, clipPath, alpha, dark, offsetX, offsetY)
        }
    }

    private fun drawBackground(
        canvas: Canvas,
        width: Float,
        height: Float,
        background: Color?,
        gradients: List<GradientLayer>,
        radii: List<Radius>,
        outline: List<PathCmd>?,
        clipPath: ClipPath?,
        alpha: Float,
        dark: Boolean,
        offsetX: Float = 0f,
        offsetY: Float = 0f,
    ) {
        val saved = canvas.save()
        if (!applyClipPath(canvas, clipPath)) {
            canvas.restoreToCount(saved)
            return
        }
        val shape = shapePath(width, height, radii, outline)
        canvas.clipPath(shape)
        if (background != null) {
            val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                color = resolveColor(background, dark, alpha)
                style = Paint.Style.FILL
            }
            canvas.drawRect(0f, 0f, width, height, paint)
        }
        // CSS background layers paint bottom-to-top (last layer first, index 0 on top).
        for (layer in gradients.asReversed()) {
            drawGradientLayer(canvas, width, height, layer, alpha, dark, offsetX, offsetY)
        }
        canvas.restoreToCount(saved)
    }

    private fun drawGradientLayer(
        canvas: Canvas,
        width: Float,
        height: Float,
        layer: GradientLayer,
        alpha: Float,
        dark: Boolean,
        offsetX: Float,
        offsetY: Float,
    ) {
        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }
        if (layer.kind == "solid") {
            val solid = layer.solid ?: return
            paint.color = resolveColor(solid, dark, alpha)
            canvas.drawRect(0f, 0f, width, height, paint)
            return
        }
        val (colors, positions) = resolveGradientStops(layer, dark, alpha)
        if (colors.isEmpty()) return
        if (colors.size == 1) {
            paint.color = colors[0]
            canvas.drawRect(0f, 0f, width, height, paint)
            return
        }
        val tile = if (layer.repeat) Shader.TileMode.REPEAT else Shader.TileMode.CLAMP
        val shader: Shader = when (layer.kind) {
            "linear" -> {
                val x0 = layer.x0 + offsetX
                val y0 = layer.y0 + offsetY
                val x1 = layer.x1 + offsetX
                val y1 = layer.y1 + offsetY
                if (x0 == x1 && y0 == y1) {
                    paint.color = colors.last()
                    canvas.drawRect(0f, 0f, width, height, paint)
                    return
                }
                LinearGradient(x0, y0, x1, y1, colors, positions, tile)
            }
            "radial" -> {
                val rx = layer.rx
                val ry = layer.ry
                if (rx <= 0f || ry <= 0f) {
                    paint.color = colors.last()
                    canvas.drawRect(0f, 0f, width, height, paint)
                    return
                }
                val cx = layer.cx + offsetX
                val cy = layer.cy + offsetY
                RadialGradient(cx, cy, rx, colors, positions, Shader.TileMode.CLAMP).also { s ->
                    if (kotlin.math.abs(rx - ry) > 1e-4f) {
                        val m = Matrix()
                        m.setScale(1f, ry / rx, cx, cy)
                        s.setLocalMatrix(m)
                    }
                }
            }
            "conic" -> {
                val cx = layer.cx + offsetX
                val cy = layer.cy + offsetY
                SweepGradient(cx, cy, colors, positions).also { s ->
                    val m = Matrix()
                    // CSS conic-gradient 0deg is 12 o'clock; Android SweepGradient 0deg is 3 o'clock.
                    m.setRotate(layer.from - 90f, cx, cy)
                    s.setLocalMatrix(m)
                }
            }
            else -> return
        }
        paint.shader = shader
        canvas.drawRect(0f, 0f, width, height, paint)
    }

    /** Resolve stops for [dark] and expand transparent edges to match CSS premultiplied interpolation. */
    private fun resolveGradientStops(layer: GradientLayer, dark: Boolean, alpha: Float): Pair<IntArray, FloatArray> {
        val raw: List<Pair<Float, Int>> = if (layer.lightStops.isNotEmpty()) {
            val src = if (dark && layer.darkStops.isNotEmpty()) layer.darkStops else layer.lightStops
            src.map { s ->
                val a = ((s.argb ushr 24) * alpha).roundToInt().coerceIn(0, 255)
                s.at.coerceIn(0f, 1f) to ((s.argb and 0x00FFFFFF) or (a shl 24))
            }
        } else {
            layer.stops.map { s -> s.at.coerceIn(0f, 1f) to resolveColor(s.color, dark, alpha) }
        }
        if (raw.isEmpty()) return IntArray(0) to FloatArray(0)
        // Expand transparent stops so unpremultiplied paths never blend through black/grey.
        val expanded = ArrayList<Pair<Float, Int>>(raw.size + 4)
        for (i in raw.indices) {
            val (at, c) = raw[i]
            val a = c ushr 24
            if (a == 0) {
                val prev = raw.getOrNull(i - 1)?.second
                val next = raw.getOrNull(i + 1)?.second
                val leftRgb = (prev ?: next ?: c) and 0x00FFFFFF
                val rightRgb = (next ?: prev ?: c) and 0x00FFFFFF
                expanded.add(at to leftRgb)
                if (rightRgb != leftRgb) expanded.add(at to rightRgb)
            } else {
                expanded.add(at to c)
            }
        }
        if (expanded.first().first > 0f) expanded.add(0, 0f to expanded.first().second)
        if (expanded.last().first < 1f) expanded.add(1f to expanded.last().second)
        // Ensure monotonic positions for Android shaders.
        var lastPos = 0f
        val colors = IntArray(expanded.size)
        val positions = FloatArray(expanded.size)
        for (i in expanded.indices) {
            val pos = max(lastPos, expanded[i].first).coerceIn(0f, 1f)
            lastPos = pos
            positions[i] = pos
            colors[i] = expanded[i].second
        }
        return colors to positions
    }

    /** White alpha-mask for a single-colour border (rounded, elliptical, dashed, dotted, or partial sides). */
    fun renderBorderMask(node: Node, sides: List<Border>): Bitmap? = bitmap(node.width, node.height) { canvas ->
        if (!applyClipPath(canvas, node.clipPath)) return@bitmap
        val white = Color(null, 100, android.graphics.Color.WHITE, android.graphics.Color.WHITE)
        val whiteSides = sides.map { if (it.visible()) it.copy(color = white) else it }
        drawBorders(canvas, node.width, node.height, node.cornerRadii(), node.outline, node.innerOutline, node.midOutline, whiteSides, 1f, dark = false)
    }

    /** Multi-colour border rendered into light & dark bitmaps with exact CSS corner-join quadrilaterals. */
    fun renderBorders(node: Node, sides: List<Border>, alpha: Float): DualBitmap? {
        val schemeAware = sides.any { it.visible() && it.color.isSchemeAware() }
        return dual(node.width, node.height, schemeAware) { canvas, dark ->
            if (!applyClipPath(canvas, node.clipPath)) return@dual
            drawBorders(canvas, node.width, node.height, node.cornerRadii(), node.outline, node.innerOutline, node.midOutline, sides, alpha, dark)
        }
    }

    private fun drawBorders(
        canvas: Canvas,
        width: Float,
        height: Float,
        radii: List<Radius>,
        outline: List<PathCmd>?,
        innerOutline: List<PathCmd>?,
        midOutline: List<PathCmd>?,
        sides: List<Border>,
        alpha: Float,
        dark: Boolean,
    ) {
        if (sides.size != 4 || width <= 0f || height <= 0f) return
        val w = FloatArray(4) { i -> if (sides[i].visible()) sides[i].width else 0f }
        if (w.all { it <= 0f }) return

        val outerRadii = reduced(radii, width, height)
        val ix = w[3]
        val iy = w[0]
        val iw = max(0f, width - w[3] - w[1])
        val ih = max(0f, height - w[0] - w[2])
        val innerRadii = reduced(
            listOf(
                Radius(max(0f, outerRadii[0].rx - w[3]), max(0f, outerRadii[0].ry - w[0])),
                Radius(max(0f, outerRadii[1].rx - w[1]), max(0f, outerRadii[1].ry - w[0])),
                Radius(max(0f, outerRadii[2].rx - w[1]), max(0f, outerRadii[2].ry - w[2])),
                Radius(max(0f, outerRadii[3].rx - w[3]), max(0f, outerRadii[3].ry - w[2])),
            ),
            iw, ih,
        )

        val outerPath = shapePath(width, height, outerRadii, outline)
        val innerPath = if (!innerOutline.isNullOrEmpty()) buildPath(innerOutline)
        else roundedRectPath(ix, iy, iw, ih, innerRadii)
        val ring = Path().apply {
            fillType = Path.FillType.EVEN_ODD
            addPath(outerPath)
            if (iw > 0f && ih > 0f) addPath(innerPath)
        }

        val visibleSolid = (0 until 4).filter { w[it] > 0f && sides[it].style == "solid" }
        val visiblePattern = (0 until 4).filter { w[it] > 0f && (sides[it].style == "dashed" || sides[it].style == "dotted") }
        val square = outerRadii.all { it.rx <= 0f && it.ry <= 0f } && outline.isNullOrEmpty()
        val solidExtend = if (square && width >= w[1] + w[3] && height >= w[0] + w[2]) 0f else 1f
        val solidQuads = sideQuads(width, height, ix, iy, iw, ih, innerRadii, extend = solidExtend)
        // Always clip to outerPath so even concave corner-shape inner paths never leak outside the border box.
        val outerSaved = canvas.save()
        canvas.clipPath(outerPath)

        // Solid sides: if every visible side is solid and shares one resolved colour, fill the whole ring in one pass.
        if (visibleSolid.isNotEmpty()) {
            val resolvedColors = visibleSolid.map { resolveColor(sides[it].color, dark, alpha) }
            if (visiblePattern.isEmpty() && visibleSolid.size == w.count { it > 0f } && resolvedColors.distinct().size == 1) {
                val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                    color = resolvedColors[0]
                    style = Paint.Style.FILL
                }
                canvas.drawPath(ring, paint)
            } else {
                // Group solid sides by colour so shared corners have no antialiasing seam.
                val groups = LinkedHashMap<Int, MutableList<Int>>()
                for (i in visibleSolid.indices) {
                    val side = visibleSolid[i]
                    groups.getOrPut(resolvedColors[i]) { mutableListOf() }.add(side)
                }
                for ((argb, groupSides) in groups) {
                    val saved = canvas.save()
                    val clip = Path()
                    for (side in groupSides) addQuad(clip, solidQuads[side])
                    canvas.clipPath(clip)
                    val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                        color = argb
                        style = Paint.Style.FILL
                    }
                    canvas.drawPath(ring, paint)
                    canvas.restoreToCount(saved)
                }
            }
        }

        // Patterned (dashed / dotted) sides stroked along the inset centreline inside the border ring + side quad.
        if (visiblePattern.isNotEmpty()) {
            val patternQuads = sideQuads(width, height, ix, iy, iw, ih, innerRadii, extend = 0f)
            val uniformPattern = visiblePattern.size == 4 &&
                w.all { it == w[0] } &&
                sides.all { it.style == sides[0].style } &&
                sides.map { resolveColor(it.color, dark, alpha) }.distinct().size == 1

            val mx = w[3] / 2f
            val my = w[0] / 2f
            val mw = max(0f, width - (w[3] + w[1]) / 2f)
            val mh = max(0f, height - (w[0] + w[2]) / 2f)
            val midRadii = reduced(
                List(4) { i -> Radius((outerRadii[i].rx + innerRadii[i].rx) / 2f, (outerRadii[i].ry + innerRadii[i].ry) / 2f) },
                mw, mh,
            )
            val midPath = if (!midOutline.isNullOrEmpty()) buildPath(midOutline)
            else roundedRectPath(mx, my, mw, mh, midRadii)

            if (uniformPattern) {
                val saved = canvas.save()
                canvas.clipPath(ring)
                canvas.drawPath(midPath, patternPaint(sides[0].style, w[0], resolveColor(sides[0].color, dark, alpha)))
                canvas.restoreToCount(saved)
            } else {
                for (side in visiblePattern) {
                    val saved = canvas.save()
                    canvas.clipPath(ring)
                    val quadClip = Path().also { addQuad(it, patternQuads[side]) }
                    canvas.clipPath(quadClip)
                    val bw = w[side]
                    val paint = patternPaint(sides[side].style, bw, resolveColor(sides[side].color, dark, alpha))
                    if (outerRadii.any { it.rx > 0f || it.ry > 0f } || !midOutline.isNullOrEmpty()) {
                        canvas.drawPath(midPath, paint)
                    } else {
                        val line = Path()
                        when (side) {
                            0 -> { line.moveTo(0f, bw / 2f); line.lineTo(width, bw / 2f) }
                            1 -> { line.moveTo(width - bw / 2f, 0f); line.lineTo(width - bw / 2f, height) }
                            2 -> { line.moveTo(0f, height - bw / 2f); line.lineTo(width, height - bw / 2f) }
                            else -> { line.moveTo(bw / 2f, 0f); line.lineTo(bw / 2f, height) }
                        }
                        canvas.drawPath(line, paint)
                    }
                    canvas.restoreToCount(saved)
                }
            }
        }
        canvas.restoreToCount(outerSaved)
    }

    private fun patternPaint(style: String, width: Float, argb: Int): Paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = argb
        this.style = Paint.Style.STROKE
        strokeWidth = width
        if (style == "dotted") {
            if (width > 3f) {
                strokeCap = Paint.Cap.ROUND
                pathEffect = DashPathEffect(floatArrayOf(0.01f, width * 2f), 0f)
            } else {
                strokeCap = Paint.Cap.BUTT
                pathEffect = DashPathEffect(floatArrayOf(width, width), 0f)
            }
        } else {
            strokeCap = Paint.Cap.BUTT
            val dash = if (width >= 3f) width * 2f else width * 3f
            val gap = if (width >= 3f) width else width * 2f
            pathEffect = DashPathEffect(floatArrayOf(dash, gap), 0f)
        }
    }

    /** Chord-extended corner-join quadrilaterals matching `host/painted/src/paint/border.rs:side_quads`. */
    private fun sideQuads(
        w: Float,
        h: Float,
        ix: Float,
        iy: Float,
        iw: Float,
        ih: Float,
        innerRadii: List<Radius>,
        extend: Float,
    ): Array<FloatArray> {
        val ox = floatArrayOf(0f, w, w, 0f)
        val oy = floatArrayOf(0f, 0f, h, h)
        val nx = floatArrayOf(ix, ix + iw, ix + iw, ix)
        val ny = floatArrayOf(iy, iy, iy + ih, iy + ih)
        val axDir = floatArrayOf(1f, -1f, -1f, 1f)
        val byDir = floatArrayOf(1f, 1f, -1f, -1f)
        val jOx = FloatArray(4); val jOy = FloatArray(4)
        val jPx = FloatArray(4); val jPy = FloatArray(4)
        for (c in 0 until 4) {
            val oX = ox[c]; val oY = oy[c]
            var pX = nx[c]; var pY = ny[c]
            val r = innerRadii[c]
            if (r.rx > 0f || r.ry > 0f) {
                val aX = pX + axDir[c] * r.rx; val aY = pY
                val bX = pX; val bY = pY + byDir[c] * r.ry
                lineIntersection(oX, oY, pX, pY, aX, aY, bX, bY)?.let { (hx, hy) -> pX = hx; pY = hy }
            }
            val dx = pX - oX; val dy = pY - oY
            val len = kotlin.math.hypot(dx.toDouble(), dy.toDouble()).toFloat()
            if (len > 0f && extend > 0f) {
                val ux = dx / len * extend; val uy = dy / len * extend
                jOx[c] = oX - ux; jOy[c] = oY - uy
                jPx[c] = pX + ux; jPy[c] = pY + uy
            } else {
                jOx[c] = oX; jOy[c] = oY
                jPx[c] = pX; jPy[c] = pY
            }
        }
        return Array(4) { side ->
            val next = (side + 1) % 4
            floatArrayOf(jOx[side], jOy[side], jPx[side], jPy[side], jPx[next], jPy[next], jOx[next], jOy[next])
        }
    }

    private fun lineIntersection(
        x1: Float, y1: Float, x2: Float, y2: Float,
        x3: Float, y3: Float, x4: Float, y4: Float,
    ): Pair<Float, Float>? {
        val denom = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4)
        if (kotlin.math.abs(denom) < 1e-6f) return null
        val t = ((x1 - x3) * (y3 - y4) - (y1 - y3) * (x3 - x4)) / denom
        return (x1 + t * (x2 - x1)) to (y1 + t * (y2 - y1))
    }

    private fun addQuad(path: Path, q: FloatArray) {
        path.moveTo(q[0], q[1])
        path.lineTo(q[2], q[3])
        path.lineTo(q[4], q[5])
        path.lineTo(q[6], q[7])
        path.close()
    }

    // -------------------------------------------------------------------------
    // Symbols & Raster Images
    // -------------------------------------------------------------------------

    /** White alpha-mask for a `symbol:` icon at its exact placed rect, tinted live via `setImageTintList`. */
    fun renderSymbolMask(node: Node, image: Image, sym: SymbolData): Bitmap? = bitmap(node.width, node.height) { canvas ->
        if (!applyClipPath(canvas, node.clipPath)) return@bitmap
        drawSymbol(canvas, node, image, sym, android.graphics.Color.WHITE)
    }

    private fun drawSymbol(canvas: Canvas, node: Node, image: Image, sym: SymbolData, argb: Int) {
        val cb = image.contentBox ?: floatArrayOf(0f, 0f, node.width, node.height)
        val cw = cb[2]; val ch = cb[3]
        if (cw <= 0f || ch <= 0f) return
        val rx = sym.rect[0]; val ry = sym.rect[1]; val rw = sym.rect[2]; val rh = sym.rect[3]
        if (rw <= 0f || rh <= 0f) return

        val saved = canvas.save()
        val contentRadii = image.contentRadii ?: List(4) { Radius(0f, 0f) }
        canvas.clipPath(roundedRectPath(cb[0], cb[1], cw, ch, contentRadii))

        val bx = sym.viewBox[0]; val by = sym.viewBox[1]
        val bw = sym.viewBox[2].coerceAtLeast(1e-3f)
        val bh = sym.viewBox[3].coerceAtLeast(1e-3f)
        val s = min(rw / bw, rh / bh)
        val tx = rx + (rw - bw * s) / 2f
        val ty = ry + (rh - bh * s) / 2f

        val m = Matrix()
        m.postTranslate(-bx, -by)
        if (sym.mirror) {
            m.postScale(-1f, 1f)
            m.postTranslate(bw, 0f)
        }
        m.postScale(s, s)
        m.postTranslate(tx, ty)

        val weight = sym.weight.toFloat().coerceIn(100f, 900f)
        val stroke = (1.1f + (weight - 100f) / 400f) * bw / 24f

        val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            color = argb
            if (sym.filled) {
                style = Paint.Style.FILL
            } else {
                style = Paint.Style.STROKE
                strokeWidth = stroke * s
                strokeCap = Paint.Cap.ROUND
                strokeJoin = Paint.Join.ROUND
                strokeMiter = 4f
            }
        }
        for (ops in sym.paths) {
            val path = buildPath(ops)
            path.transform(m)
            if (sym.filled) {
                path.fillType = if (sym.evenOdd) Path.FillType.EVEN_ODD else Path.FillType.WINDING
            }
            canvas.drawPath(path, paint)
        }
        canvas.restoreToCount(saved)
    }

    private class DecodedRaster(val bitmap: Bitmap, val naturalW: Float, val naturalH: Float)

    /** Decode and place a raster image (`app:/data|cache|tmp/...` or bundled `assets/...`). */
    fun renderRaster(node: Node, image: Image, asTemplateMask: Boolean = false): Bitmap? {
        val cb = image.contentBox ?: floatArrayOf(0f, 0f, node.width, node.height)
        val cw = cb[2]; val ch = cb[3]
        if (cw <= 0f || ch <= 0f) return null
        val decoded = decodeRaster(image.src, cw * scale, ch * scale, image.fit) ?: return null
        return try {
            bitmap(node.width, node.height) { canvas ->
                if (!applyClipPath(canvas, node.clipPath)) return@bitmap
                drawRaster(canvas, node, image, decoded, asTemplateMask)
            }
        } finally {
            if (!decoded.bitmap.isRecycled) decoded.bitmap.recycle()
        }
    }

    private fun drawRaster(canvas: Canvas, node: Node, image: Image, decoded: DecodedRaster, asTemplateMask: Boolean) {
        val cb = image.contentBox ?: floatArrayOf(0f, 0f, node.width, node.height)
        val cx = cb[0]; val cy = cb[1]; val cw = cb[2]; val ch = cb[3]
        if (cw <= 0f || ch <= 0f) return
        val nw = decoded.naturalW
        val nh = decoded.naturalH
        if (nw <= 0f || nh <= 0f) return

        // CSS object-fit uses natural CSS px (1 image px == 1 dp here), independent of display density.
        val (dw, dh) = when (image.fit) {
            "contain" -> { val s = min(cw / nw, ch / nh); nw * s to nh * s }
            "cover" -> { val s = max(cw / nw, ch / nh); nw * s to nh * s }
            "none" -> nw to nh
            "scale-down" -> { val s = min(min(cw / nw, ch / nh), 1f); nw * s to nh * s }
            else -> cw to ch
        }
        val pos = image.position
        val dx = cx + pos[1] + pos[0] * (cw - dw)
        val dy = cy + pos[3] + pos[2] * (ch - dh)

        val saved = canvas.save()
        val contentRadii = image.contentRadii ?: List(4) { Radius(0f, 0f) }
        val clipShape = if (!node.innerOutline.isNullOrEmpty()) buildPath(node.innerOutline)
        else if (!node.outline.isNullOrEmpty() && node.borderSides()?.any { it.visible() } != true) buildPath(node.outline)
        else roundedRectPath(cx, cy, cw, ch, contentRadii)
        canvas.clipPath(clipShape)
        if (!node.innerOutline.isNullOrEmpty() || !node.outline.isNullOrEmpty()) {
            canvas.clipRect(cx, cy, cx + cw, cy + ch)
        }
        val paint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
        if (asTemplateMask) {
            paint.colorFilter = PorterDuffColorFilter(android.graphics.Color.WHITE, PorterDuff.Mode.SRC_IN)
        }
        canvas.drawBitmap(decoded.bitmap, null, RectF(dx, dy, dx + dw, dy + dh), paint)
        canvas.restoreToCount(saved)
    }

    private fun decodeRaster(src: String, targetW: Float, targetH: Float, fit: String): DecodedRaster? {
        if (src.isEmpty() || src.startsWith("symbol:")) return null
        val file = resolveConfinedFile(src)
        if (file != null) {
            return decodeFile(file, targetW, targetH, fit)
        }
        if (!src.startsWith("app:/") && assetRoots.isEmpty()) {
            val assetPath = sanitizeRelativeAsset(src) ?: return null
            return decodeAsset(assetPath, targetW, targetH, fit)
        }
        return null
    }

    private fun decodeFile(file: File, targetW: Float, targetH: Float, fit: String): DecodedRaster? {
        var natW = 0
        var natH = 0
        val bmp = runCatching {
            val source = ImageDecoder.createSource(file)
            ImageDecoder.decodeBitmap(source) { decoder, info, _ ->
                natW = info.size.width
                natH = info.size.height
                configureDecoder(decoder, natW, natH, targetW, targetH, fit)
            }
        }.getOrNull()
        if (bmp != null) {
            return DecodedRaster(bmp, if (natW > 0) natW.toFloat() else bmp.width.toFloat(), if (natH > 0) natH.toFloat() else bmp.height.toFloat())
        }
        return runCatching { decodeFileFallback(file, targetW, targetH, fit) }.getOrNull()
    }

    private fun decodeAsset(assetPath: String, targetW: Float, targetH: Float, fit: String): DecodedRaster? {
        val candidates = if (assetPath.startsWith("assets/")) {
            listOf("app/$assetPath", assetPath, assetPath.removePrefix("assets/"))
        } else {
            listOf("app/assets/$assetPath", "app/$assetPath", "assets/$assetPath", assetPath)
        }
        val candidate = candidates.firstOrNull { path ->
            runCatching { context.assets.open(path).close(); true }.getOrDefault(false)
        } ?: return null
        var natW = 0
        var natH = 0
        val bmp = runCatching {
            val source = ImageDecoder.createSource(context.assets, candidate)
            ImageDecoder.decodeBitmap(source) { decoder, info, _ ->
                natW = info.size.width
                natH = info.size.height
                configureDecoder(decoder, natW, natH, targetW, targetH, fit)
            }
        }.getOrNull()
        if (bmp != null) {
            return DecodedRaster(bmp, if (natW > 0) natW.toFloat() else bmp.width.toFloat(), if (natH > 0) natH.toFloat() else bmp.height.toFloat())
        }
        return runCatching { decodeAssetFallback(candidate, targetW, targetH, fit) }.getOrNull()
    }

    private fun configureDecoder(decoder: ImageDecoder, natW: Int, natH: Int, targetW: Float, targetH: Float, fit: String) {
        decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
        if (natW <= 0 || natH <= 0) return
        var w: Float
        var h: Float
        when (fit) {
            "cover" -> {
                val s = min(max(targetW / natW, targetH / natH), 1f)
                w = natW * s; h = natH * s
            }
            "fill" -> {
                w = min(targetW, natW.toFloat()); h = min(targetH, natH.toFloat())
            }
            "none" -> {
                w = natW.toFloat(); h = natH.toFloat()
            }
            else -> {
                val s = min(min(targetW / natW, targetH / natH), 1f)
                w = natW * s; h = natH * s
            }
        }
        val maxSide = MAX_DIM.toFloat()
        if (w > maxSide || h > maxSide) {
            val shrink = min(maxSide / w, maxSide / h)
            w *= shrink; h *= shrink
        }
        decoder.setTargetSize(w.roundToInt().coerceAtLeast(1), h.roundToInt().coerceAtLeast(1))
    }

    private fun decodeFileFallback(file: File, targetW: Float, targetH: Float, fit: String): DecodedRaster? {
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeFile(file.path, bounds)
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null
        val sample = computeSampleSize(bounds.outWidth, bounds.outHeight, targetW, targetH, fit)
        val bmp = BitmapFactory.decodeFile(file.path, BitmapFactory.Options().apply {
            inSampleSize = sample
            inPreferredConfig = Bitmap.Config.ARGB_8888
        }) ?: return null
        return DecodedRaster(bmp, bounds.outWidth.toFloat(), bounds.outHeight.toFloat())
    }

    private fun decodeAssetFallback(candidate: String, targetW: Float, targetH: Float, fit: String): DecodedRaster? {
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        context.assets.open(candidate).use { BitmapFactory.decodeStream(it, null, bounds) }
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null
        val sample = computeSampleSize(bounds.outWidth, bounds.outHeight, targetW, targetH, fit)
        val bmp = context.assets.open(candidate).use {
            BitmapFactory.decodeStream(it, null, BitmapFactory.Options().apply {
                inSampleSize = sample
                inPreferredConfig = Bitmap.Config.ARGB_8888
            })
        } ?: return null
        return DecodedRaster(bmp, bounds.outWidth.toFloat(), bounds.outHeight.toFloat())
    }

    private fun computeSampleSize(natW: Int, natH: Int, targetW: Float, targetH: Float, fit: String): Int {
        val maxW = if (fit == "none") min(natW, MAX_DIM) else max(1, min(MAX_DIM, ceil(targetW).toInt()))
        val maxH = if (fit == "none") min(natH, MAX_DIM) else max(1, min(MAX_DIM, ceil(targetH).toInt()))
        var sample = 1
        while (natW / sample > MAX_DIM || natH / sample > MAX_DIM ||
            (natW / (sample * 2) >= maxW && natH / (sample * 2) >= maxH)
        ) {
            sample *= 2
        }
        return sample
    }

    /** Confine `app:/data|cache|tmp/...` and asset files strictly inside their canonical root (refusing `..` & symlinks). */
    internal fun resolveConfinedFile(src: String): File? {
        if (src.contains('\u0000') || src.contains('\\')) return null
        if (src.startsWith("app:/")) {
            val id = appId?.takeIf { isSafeAppId(it) } ?: return null
            val parts = src.removePrefix("app:/").split('/')
            if (parts.size < 2) return null
            val root = when (parts[0]) {
                "data" -> File(context.filesDir, "data/exact/$id/data")
                "cache" -> File(context.cacheDir, "exact/$id/cache")
                "tmp" -> File(context.cacheDir, "exact/$id/temporary")
                else -> return null
            }
            val rel = parts.drop(1)
            return walkConfined(root, rel)
        }
        val relPath = sanitizeRelativeAsset(src) ?: return null
        val relParts = relPath.split('/')
        // Under a delivered OTA cohort (`assetRoots` non-empty), honour AssetSet tombstones and never fall through to APK assets.
        val roots = if (assetRoots.isNotEmpty()) assetRoots else listOf(File(context.filesDir, "app"))
        for (root in roots) {
            walkConfined(root, relParts)?.let { return it }
            if (!relPath.startsWith("assets/")) {
                walkConfined(root, listOf("assets") + relParts)?.let { return it }
            }
        }
        return null
    }

    private fun walkConfined(root: File, parts: List<String>): File? {
        if (parts.isEmpty() || parts.any { it.isEmpty() || it == "." || it == ".." }) return null
        if (!root.isDirectory) return null
        val base = runCatching { root.canonicalFile }.getOrNull() ?: return null
        var current = base
        for (seg in parts) {
            current = File(current, seg)
            if (runCatching { Files.isSymbolicLink(current.toPath()) }.getOrDefault(true)) return null
        }
        val resolved = runCatching { current.canonicalFile }.getOrNull() ?: return null
        val basePrefix = base.path.trimEnd(File.separatorChar) + File.separatorChar
        if (!resolved.path.startsWith(basePrefix) || !resolved.isFile) return null
        return resolved
    }

    private fun sanitizeRelativeAsset(src: String): String? {
        val cleaned = src.trimStart('/')
        if (cleaned.isEmpty() || cleaned.contains('\u0000') || cleaned.contains('\\')) return null
        val parts = cleaned.split('/')
        if (parts.any { it.isEmpty() || it == "." || it == ".." }) return null
        return cleaned
    }

    private fun isSafeAppId(id: String): Boolean =
        id.isNotEmpty() && id != "." && id != ".." && !id.startsWith('.') && !id.contains("..") &&
            id.all { it in 'a'..'z' || it in 'A'..'Z' || it in '0'..'9' || it == '.' || it == '-' || it == '_' }

    // -------------------------------------------------------------------------
    // Circular Progress Ring
    // -------------------------------------------------------------------------

    /** White alpha-mask circular capacity ring (track @ 22% alpha, sweep arc @ 100% alpha), tinted live via role. */
    fun renderCircularProgressMask(width: Float, height: Float, fraction: Float): Bitmap? = bitmap(width, height) { canvas ->
        drawCircularProgress(canvas, width, height, fraction, android.graphics.Color.WHITE)
    }

    private fun drawCircularProgress(canvas: Canvas, width: Float, height: Float, fraction: Float, argb: Int) {
        val side = min(width, height)
        if (side <= 0f) return
        val stroke = (side * 0.12f).coerceIn(2f, 8f)
        val inset = stroke / 2f
        val left = (width - side) / 2f + inset
        val top = (height - side) / 2f + inset
        val oval = RectF(left, top, left + side - stroke, top + side - stroke)
        val baseAlpha = argb ushr 24
        val rgb = argb and 0x00FFFFFF

        val trackPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
            style = Paint.Style.STROKE
            strokeWidth = stroke
            color = rgb or ((baseAlpha * 0.22f).roundToInt().coerceIn(0, 255) shl 24)
        }
        canvas.drawOval(oval, trackPaint)

        val sweep = 360f * fraction.coerceIn(0f, 1f)
        if (sweep > 0f) {
            val arcPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                style = Paint.Style.STROKE
                strokeWidth = stroke
                strokeCap = Paint.Cap.ROUND
                color = argb
            }
            canvas.drawArc(oval, -90f, sweep, false, arcPaint)
        }
    }

    // -------------------------------------------------------------------------
    // Custom-Font & Multi-Colour / RTL Text Line Rendering
    // -------------------------------------------------------------------------

    /**
     * Render a kernel text [line] onto a bitmap when native `RemoteViews` `TextView` splitting cannot represent it
     * (mid-word colour change, multi-colour RTL line, mixed `letter-spacing`, or a bundled `@font-face` asset).
     */
    fun renderTextLine(line: Line, alpha: Float): RenderedLine? {
        if (line.text.isEmpty() || line.runs.isEmpty()) return null
        val distinctColors = line.runs.map { it.color }.distinct()
        val singleColor = distinctColors.size == 1 && distinctColors[0] != null
        val maxSize = line.runs.maxOf { it.size }.coerceAtLeast(1f)
        val pad = max(2f, maxSize * 0.2f)
        val kernelWidth = max(line.width, line.runs.maxOf { it.x + it.width } - line.x)
        val desiredWidth = measureStaticLineWidth(line)
        val widthDp = max(kernelWidth, desiredWidth) + pad * 2f
        val heightDp = max(line.height, maxSize * 1.4f) + pad * 2f
        if (widthDp <= 0f || heightDp <= 0f) return null

        val maskColor = if (singleColor) distinctColors[0] else null
        val schemeAware = maskColor == null && line.runs.any { it.color == null || it.color.isSchemeAware() }
        val drawX = pad
        val baselineInBitmap = (line.baseline - line.top).coerceAtLeast(maxSize * 0.8f) + pad
        val topDp = line.baseline - baselineInBitmap
        val leftDp = line.x - drawX

        val bitmaps = if (maskColor != null) {
            val mask = bitmap(widthDp, heightDp) { canvas ->
                drawLineToCanvas(canvas, line, drawX, baselineInBitmap, widthDp, 1f, dark = false, forceWhite = true)
            } ?: return null
            DualBitmap(mask, null)
        } else {
            dual(widthDp, heightDp, schemeAware) { canvas, dark ->
                drawLineToCanvas(canvas, line, drawX, baselineInBitmap, widthDp, alpha, dark, forceWhite = false)
            } ?: return null
        }
        return RenderedLine(bitmaps, maskColor, leftDp, topDp, widthDp, heightDp)
    }

    /** Measure Skia's single-line width so StaticLayout never wraps and silently drops trailing words on device fonts. */
    private fun measureStaticLineWidth(line: Line): Float {
        val runs = line.runs
        if (runs.isEmpty()) return 0f
        val first = runs.first()
        val firstEm = if (first.size > 0f) first.letterSpacing / first.size else 0f
        val paint = TextPaint(Paint.ANTI_ALIAS_FLAG).apply {
            textSize = first.size
            typeface = typefaceFor(first)
            if (firstEm != 0f) letterSpacing = firstEm
            if (first.tabular) fontFeatureSettings = "tnum"
        }
        val spannable = buildLineSpannable(line, first, 1f, dark = false, forceWhite = true)
        return Layout.getDesiredWidth(spannable, paint)
    }

    private fun buildLineSpannable(
        line: Line,
        first: Run,
        alpha: Float,
        dark: Boolean,
        forceWhite: Boolean,
    ): SpannableString {
        val defaultInk = Color(4, 100, 0, 0)
        val spannable = SpannableString(line.text)
        for (run in line.runs) {
            val a = run.start.coerceIn(0, spannable.length)
            val b = run.end.coerceIn(a, spannable.length)
            if (a >= b) continue
            if (run.fontAsset == null) {
                spannable.setSpan(TextAppearanceSpan(context, Inflater.styleOf(run)), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            } else {
                spannable.setSpan(TypefaceSpan(typefaceFor(run)), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            }
            if (first.size > 0f && kotlin.math.abs(run.size - first.size) > 0.01f) {
                spannable.setSpan(RelativeSizeSpan(run.size / first.size), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            }
            val argb = if (forceWhite) android.graphics.Color.WHITE
            else resolveColor(run.color ?: defaultInk, dark, alpha)
            spannable.setSpan(ForegroundColorSpan(argb), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (run.underline) spannable.setSpan(UnderlineSpan(), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            if (run.strike) spannable.setSpan(StrikethroughSpan(), a, b, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
        return spannable
    }

    private fun drawLineToCanvas(
        canvas: Canvas,
        line: Line,
        originX: Float,
        baselineY: Float,
        maxWidth: Float,
        alpha: Float,
        dark: Boolean,
        forceWhite: Boolean,
    ) {
        val runs = line.runs
        if (runs.isEmpty()) return
        val defaultInk = Color(4, 100, 0, 0)
        val first = runs.first()
        val firstEm = if (first.size > 0f) first.letterSpacing / first.size else 0f
        val paint = TextPaint(Paint.ANTI_ALIAS_FLAG).apply {
            textSize = first.size
            typeface = typefaceFor(first)
            if (firstEm != 0f) letterSpacing = firstEm
            if (first.tabular) fontFeatureSettings = "tnum"
            color = if (forceWhite) android.graphics.Color.WHITE
            else resolveColor(first.color ?: defaultInk, dark, alpha)
        }

        val uniformLetterSpacing = runs.all { r ->
            val em = if (r.size > 0f) r.letterSpacing / r.size else 0f
            kotlin.math.abs(em - firstEm) <= 1e-4f
        }
        val uniformFont = runs.all { it.fontAsset == first.fontAsset && it.family == first.family }
        if (!line.rtl && (!uniformLetterSpacing || !uniformFont)) {
            // Draw each run at its exact kernel x offset with its own Typeface & letter-spacing.
            for (run in runs) {
                val a = run.start.coerceIn(0, line.text.length)
                val b = run.end.coerceIn(a, line.text.length)
                val sub = line.text.substring(a, b)
                if (sub.isEmpty()) continue
                val rp = TextPaint(Paint.ANTI_ALIAS_FLAG).apply {
                    textSize = run.size
                    typeface = typefaceFor(run)
                    letterSpacing = if (run.size > 0f) run.letterSpacing / run.size else 0f
                    if (run.tabular) fontFeatureSettings = "tnum"
                    isUnderlineText = run.underline
                    isStrikeThruText = run.strike
                    color = if (forceWhite) android.graphics.Color.WHITE
                    else resolveColor(run.color ?: defaultInk, dark, alpha)
                }
                canvas.drawText(sub, originX + (run.x - line.x), baselineY, rp)
            }
            return
        }

        // Single StaticLayout preserves Arabic/Hebrew bidi joining and mid-word kerning across colour boundaries.
        val spannable = buildLineSpannable(line, first, alpha, dark, forceWhite)
        val desired = Layout.getDesiredWidth(spannable, paint) + 2f
        val layoutWidth = ceil(max(maxWidth, desired)).toInt().coerceAtLeast(1)
        val layout = StaticLayout.Builder.obtain(spannable, 0, spannable.length, paint, layoutWidth)
            .setAlignment(Layout.Alignment.ALIGN_NORMAL)
            .setTextDirection(if (line.rtl) TextDirectionHeuristics.RTL else TextDirectionHeuristics.LTR)
            .setIncludePad(false)
            .setMaxLines(1)
            .build()
        val top = baselineY - layout.getLineBaseline(0)
        // ALIGN_NORMAL right-aligns RTL paragraphs inside layoutWidth; compensate with getLineLeft(0) so glyphs anchor at originX.
        canvas.save()
        canvas.translate(originX - layout.getLineLeft(0), top)
        layout.draw(canvas)
        canvas.restore()
    }

    private fun typefaceFor(run: Run): Typeface {
        run.fontAsset?.let { asset ->
            loadBundledTypeface(asset)?.let { base ->
                return Typeface.create(base, run.weight.coerceIn(100, 900), run.italic)
            }
        }
        val base = when (run.family) {
            "serif" -> Typeface.SERIF
            "monospace" -> Typeface.MONOSPACE
            else -> Typeface.SANS_SERIF
        }
        return Typeface.create(base, run.weight.coerceIn(100, 900), run.italic)
    }

    private fun loadBundledTypeface(asset: String): Typeface? = typefaces.getOrPut(asset) {
        resolveConfinedFile(asset)?.let { file ->
            runCatching { Typeface.createFromFile(file) }.getOrNull()
        } ?: if (assetRoots.isNotEmpty()) {
            null
        } else run {
            val cleaned = sanitizeRelativeAsset(asset) ?: return@getOrPut null
            val candidates = if (cleaned.startsWith("assets/")) {
                listOf("app/$cleaned", cleaned, cleaned.removePrefix("assets/"))
            } else {
                listOf("app/assets/$cleaned", "app/$cleaned", "assets/$cleaned", cleaned)
            }
            candidates.firstNotNullOfOrNull { path ->
                runCatching { Typeface.createFromAsset(context.assets, path) }.getOrNull()
            }
        }
    }

    // -------------------------------------------------------------------------
    // Full Subtree Compositing (overlapping opacity, clip-path containers, deep trees)
    // -------------------------------------------------------------------------

    fun renderSubtree(
        node: Node,
        alpha: Float,
        nowMs: Double,
        keyguard: Boolean = false,
        parentPublic: Boolean = false,
    ): DualBitmap? {
        val schemeAware = isSubtreeSchemeAware(node) || keyguard
        val decodedRasters = java.util.IdentityHashMap<Node, DecodedRaster>()
        fun prefetch(n: Node, curPublic: Boolean) {
            val nodePublic = when (n.privacy) {
                "public" -> true
                "private", "sensitive" -> false
                else -> curPublic
            }
            val img = n.image
            if (img != null && img.symbol == null && (!keyguard || nodePublic)) {
                val cb = img.contentBox ?: floatArrayOf(0f, 0f, n.width, n.height)
                decodeRaster(img.src, cb[2] * scale, cb[3] * scale, img.fit)?.let { decodedRasters[n] = it }
            }
            for (c in n.children) prefetch(c, nodePublic)
        }
        prefetch(node, parentPublic)
        return try {
            dual(node.width, node.height, schemeAware) { canvas, dark ->
                drawSubtreeNode(
                    canvas, node, 0f, 0f, alpha, dark, nowMs, isRoot = true,
                    rasters = decodedRasters, keyguard = keyguard, parentPublic = parentPublic,
                )
            }
        } finally {
            for (d in decodedRasters.values) if (!d.bitmap.isRecycled) d.bitmap.recycle()
        }
    }

    private fun isSubtreeSchemeAware(node: Node): Boolean {
        if (node.background?.isSchemeAware() == true) return true
        if (node.gradients.any { it.isSchemeAware() }) return true
        if (node.borderSides()?.any { it.visible() && it.color.isSchemeAware() } == true) return true
        if (node.progress?.color?.isSchemeAware() == true) return true
        if (node.image?.let { (it.symbol != null && it.color == null) || it.color?.isSchemeAware() == true || it.tint?.isSchemeAware() == true } == true) return true
        if (node.lines.any { l -> l.runs.any { it.color == null || it.color.isSchemeAware() } }) return true
        return node.children.any(::isSubtreeSchemeAware)
    }

    private fun drawSubtreeNode(
        canvas: Canvas,
        node: Node,
        ox: Float,
        oy: Float,
        parentAlpha: Float,
        dark: Boolean,
        nowMs: Double,
        isRoot: Boolean,
        rasters: Map<Node, DecodedRaster> = emptyMap(),
        keyguard: Boolean = false,
        parentPublic: Boolean = false,
    ) {
        val x = if (isRoot) 0f else ox + node.x
        val y = if (isRoot) 0f else oy + node.y
        val ownAlpha = if (isRoot) parentAlpha * node.opacity else node.opacity
        val publicNode = when (node.privacy) {
            "public" -> true
            "private", "sensitive" -> false
            else -> parentPublic
        }
        val redacted = keyguard && !publicNode
        val saved = canvas.save()
        canvas.translate(x, y)
        if (ownAlpha < 1f) {
            canvas.saveLayerAlpha(null, (ownAlpha * 255f).roundToInt().coerceIn(0, 255))
        }
        if (!applyClipPath(canvas, node.clipPath)) {
            canvas.restoreToCount(saved)
            return
        }
        if (node.background != null || node.gradients.isNotEmpty()) {
            drawBackground(canvas, node.width, node.height, node.background, node.gradients, node.cornerRadii(), node.outline, null, 1f, dark)
        }
        node.borderSides()?.let { sides ->
            drawBorders(canvas, node.width, node.height, node.cornerRadii(), node.outline, node.innerOutline, node.midOutline, sides, 1f, dark)
        }
        if (node.clip) {
            val sides = node.borderSides()
            val bw = FloatArray(4) { i -> if (sides != null && sides[i].visible()) sides[i].width else 0f }
            val ix = bw[3]
            val iy = bw[0]
            val iw = max(0f, node.width - bw[3] - bw[1])
            val ih = max(0f, node.height - bw[0] - bw[2])
            val outerR = reduced(node.cornerRadii(), node.width, node.height)
            val innerR = reduced(
                listOf(
                    Radius(max(0f, outerR[0].rx - bw[3]), max(0f, outerR[0].ry - bw[0])),
                    Radius(max(0f, outerR[1].rx - bw[1]), max(0f, outerR[1].ry - bw[0])),
                    Radius(max(0f, outerR[2].rx - bw[1]), max(0f, outerR[2].ry - bw[2])),
                    Radius(max(0f, outerR[3].rx - bw[3]), max(0f, outerR[3].ry - bw[2])),
                ),
                iw, ih,
            )
            val clipShape = if (!node.innerOutline.isNullOrEmpty()) buildPath(node.innerOutline)
            else if (!node.outline.isNullOrEmpty() && bw.all { it <= 0f }) buildPath(node.outline)
            else roundedRectPath(ix, iy, iw, ih, innerR)
            canvas.clipPath(clipShape)
        }
        if (redacted) {
            val pillPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                color = resolveColor(Color(4, 18, 0, 0), dark)
                style = Paint.Style.FILL
            }
            node.image?.let {
                val r = min(node.width, node.height) / 4f
                canvas.drawRoundRect(0f, 0f, node.width, node.height, r, r, pillPaint)
            }
            for (line in node.lines) {
                val first = line.runs.firstOrNull() ?: continue
                val last = line.runs.last()
                val pillH = (first.size * 0.85f).coerceAtLeast(6f)
                val pillW = (last.x + last.width - first.x).coerceAtLeast(pillH)
                val pillY = (line.baseline - pillH * 0.85f).coerceAtLeast(0f)
                canvas.drawRoundRect(first.x, pillY, first.x + pillW, pillY + pillH, pillH / 2f, pillH / 2f, pillPaint)
            }
            node.progress?.let {
                val r = min(node.width, node.height) / 2f
                canvas.drawRoundRect(0f, 0f, node.width, node.height, r, r, pillPaint)
            }
            for (child in node.children) {
                drawSubtreeNode(canvas, child, 0f, 0f, 1f, dark, nowMs, isRoot = false, rasters = rasters, keyguard = keyguard, parentPublic = false)
            }
            canvas.restoreToCount(saved)
            return
        }
        node.image?.let { img ->
            if (img.symbol != null) {
                val argb = resolveColor(img.color ?: Color(4, 100, 0, 0), dark)
                drawSymbol(canvas, node, img, img.symbol, argb)
            } else {
                rasters[node]?.let { decoded ->
                    val tint = img.tint?.let { resolveColor(it, dark) }
                    if (tint != null) {
                        val savedImg = canvas.saveLayer(0f, 0f, node.width, node.height, null)
                        drawRaster(canvas, node, img, decoded, asTemplateMask = true)
                        canvas.drawColor(tint, PorterDuff.Mode.SRC_IN)
                        canvas.restoreToCount(savedImg)
                    } else {
                        drawRaster(canvas, node, img, decoded, asTemplateMask = false)
                    }
                }
            }
        }
        node.progress?.let { prog ->
            val argb = resolveColor(prog.color, dark)
            val frac = if (prog.indeterminate) 0.35f else prog.fraction(nowMs)
            if (prog.circular) {
                drawCircularProgress(canvas, node.width, node.height, frac, argb)
            } else {
                val h = node.height.coerceAtLeast(2f)
                val r = h / 2f
                val track = Paint(Paint.ANTI_ALIAS_FLAG).apply {
                    color = (argb and 0x00FFFFFF) or (((argb ushr 24) * 0.22f).roundToInt().coerceIn(0, 255) shl 24)
                }
                canvas.drawRoundRect(0f, 0f, node.width, h, r, r, track)
                val fillW = (node.width * frac).coerceIn(0f, node.width)
                if (fillW > 0f) {
                    val fill = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = argb }
                    canvas.drawRoundRect(0f, 0f, fillW, h, r, r, fill)
                }
            }
        }
        for (line in node.lines) {
            drawLineToCanvas(canvas, line, line.x, line.baseline, max(node.width, line.width) + 4f, 1f, dark, forceWhite = false)
        }
        for (child in node.children) {
            drawSubtreeNode(canvas, child, 0f, 0f, 1f, dark, nowMs, isRoot = false, rasters = rasters, keyguard = keyguard, parentPublic = publicNode)
        }
        canvas.restoreToCount(saved)
    }

    companion object {
        /** Circle-to-cubic control distance for a quarter arc (matching `border.rs`). */
        private const val K = 0.5522848f

        /** Maximum pixel dimension per bitmap so a single card cannot blow Binder's parcel cap. */
        private const val MAX_DIM = 1024

        /** Smooth gradient fills cap at 1.5x density so full-card gradients stay well inside AppWidgetService limits. */
        private const val GRADIENT_MAX_SCALE = 1.5f

        /** Soft per-render bitmap memory budget (2 MB per RemoteViews size) before adaptive downscaling kicks in. */
        private const val MAX_RENDER_BYTES = 2L * 1024L * 1024L

        /** Floor allocation when adapting after budget exhaustion so small icons/rings remain legible. */
        private const val MIN_BITMAP_BYTES = 16L * 1024L
    }
}
