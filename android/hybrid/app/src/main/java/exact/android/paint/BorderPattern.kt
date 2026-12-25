package exact.android

import android.graphics.Canvas
import android.graphics.DashPathEffect
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PathMeasure
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.floor
import kotlin.math.hypot

internal const val BORDER_PATTERNS = true
private const val DOTTED = 4
private const val DASHED = 5

open class BorderHost : ShadowHost() {
    private val patterns = HashMap<SceneNode, Int>()

    /** One pattern a byte: the top side in the lowest, then clockwise. */
    internal fun borderPattern(node: SceneNode) = patterns[node] ?: 0

    internal fun removeBorderPattern(node: SceneNode) {
        patterns.remove(node)
    }

    internal fun SceneState.readBorderPattern(node: SceneNode, buf: ByteBuffer) {
        val before = borderPattern(node)
        if (buf.get(buf.position()).toInt() == 0x21) {
            buf.get()
            patterns[node] = buf.int
        } else removeBorderPattern(node)
        if (borderPattern(node) != before) markEnclosingRowDirty(node.id)
    }
}

/** The stroke that [drawBoxBorders] takes also carries the patterns of the box. */
internal class BorderStroke(flags: Int) : Paint(flags) {
    /** As [BorderHost.borderPattern] returns them. */
    var patterns = 0

    fun pattern(side: Int) = patterns ushr (8 * side) and 0xff
}

/**
 * Draws a border with a dashed or dotted side, and returns false for any other. Sides run clockwise
 * from the top. [radii] holds the outer corners. [ring] and [radii] are scratch space.
 */
internal fun drawBorderPatterns(
    canvas: Canvas, w: Float, h: Float, widths: FloatArray, inks: IntArray, radii: FloatArray?,
    ring: BoxPath, stroke: BorderStroke, fill: Paint,
): Boolean {
    fun patterned(side: Int) = stroke.pattern(side) == DOTTED || stroke.pattern(side) == DASHED
    val sides = (0..3).filter { widths[it] > 0f }
    if (w <= 0f || h <= 0f || sides.none { patterned(it) && inks[it] ushr 24 != 0 }) return false
    val inner = radii ?: FloatArray(8)
    insetRadii(inner, w, h, 0f, 0f, 0f, 0f)
    val outer = inner.copyOf()
    ring.setBorderRing(w, h, widths[0], widths[1], widths[2], widths[3], inner)
    val outline by lazy(LazyThreadSafetyMode.NONE) { middleLine(w, h, widths, outer, inner) }
    // As on the web, a side between two square inner corners is a straight line of its own.
    // The others are parts of the outline.
    fun curved(side: Int) = (0..3).any { inner[(2 * side + it) and 7] > 0f }
    // At a corner a dash grows to the width of the other side.
    fun reach(side: Int) = maxOf(widths[side], widths[(side + 1) and 3], widths[(side + 3) and 3])
    // Whether the line of [side] may run on over [other], a side in the same ink. Two clips that meet leave
    // a gap between them. The web cuts only where patterns differ, which a dash over the corner hides.
    fun covers(side: Int, other: Int) = when {
        !patterned(other) -> true
        !curved(side) -> stroke.pattern(other) == stroke.pattern(side) ||
            stroke.pattern(side) == DOTTED && !curved(other) && widths[side] <= widths[other]
        else -> curved(other) && stroke.pattern(other) == stroke.pattern(side) &&
            widths[other] == widths[side] && reach(other) >= reach(side)
    }

    fun drawPattern(side: Int, ink: Int) {
        val width = widths[side]
        val dotted = stroke.pattern(side) == DOTTED
        // The web draws dots up to 3 pixels of the screen wide as squares.
        val round = dotted && width > 3f
        val curved = curved(side)
        val across = side == 0 || side == 2
        val length = if (curved) PathMeasure(outline, true).length else if (across) w else h
        stroke.color = ink
        // The clip to the ring gives a curved dash its shape.
        stroke.strokeWidth = if (curved && !round) 2 * reach(side) else width
        stroke.strokeCap = if (round) Paint.Cap.ROUND else Paint.Cap.BUTT
        stroke.pathEffect = dashes(length, width, round, dotted, curved)
        if (curved) {
            canvas.drawPath(outline, stroke)
        } else {
            val middle = if (side == 0 || side == 3) width / 2 else (if (across) h else w) - width / 2
            // A round dot is centred half a width from the end. Square dots start at the far end.
            val from = if (round) width / 2 else if (dotted) length else 0f
            val to = if (dotted && !round) 0f else length
            if (across) {
                canvas.drawLine(from, middle, to, middle, stroke)
            } else {
                canvas.drawLine(middle, from, middle, to, stroke)
            }
        }
        stroke.pathEffect = null
        stroke.strokeCap = Paint.Cap.BUTT
    }

    val part = Path()
    fun clip(kept: List<Int>) {
        if (kept.size == sides.size) return
        part.rewind()
        for (side in kept) part.addSide(w, h, widths, inner, side)
        canvas.clipPath(part)
    }
    for ((ink, group) in sides.groupBy { inks[it] }) {
        val alpha = ink ushr 24
        if (alpha == 0) continue
        val (dashed, solid) = group.partition(::patterned)
        val lines = dashed.groupBy { if (curved(it)) Triple(stroke.pattern(it), widths[it], reach(it)) else it }.values
        // Sides in one ink overlap at the corners, so they are drawn opaque and fade together.
        val fades = alpha != 0xff && lines.size + minOf(solid.size, 1) > 1
        val all = if (fades) canvas.saveLayerAlpha(0f, 0f, w, h, alpha) else canvas.save()
        val color = if (fades) ink or (0xff shl 24) else ink
        if (solid.isNotEmpty()) {
            val save = canvas.save()
            clip(solid)
            fill.color = color
            canvas.drawPath(ring, fill)
            canvas.restoreToCount(save)
        }
        for ((side) in lines) {
            val save = canvas.save()
            clip(group.filter { covers(side, it) })
            if (outer.any { it > 0f }) canvas.clipPath(ring)
            drawPattern(side, color)
            canvas.restoreToCount(save)
        }
        canvas.restoreToCount(all)
    }
    return true
}

/** The line halfway between the [outer] and [inner] corners. It starts at the top left, as on the web. */
private fun middleLine(w: Float, h: Float, widths: FloatArray, outer: FloatArray, inner: FloatArray) = Path().apply {
    // Diameters, which the insets of a wide side can leave too large for the line.
    val corners = FloatArray(8) { outer[it] + inner[it] }
    val left = widths[3] / 2
    val top = widths[0] / 2
    val right = w - widths[1] / 2
    val bottom = h - widths[2] / 2
    insetRadii(corners, 2 * (right - left), 2 * (bottom - top), 0f, 0f, 0f, 0f)
    moveTo(left + corners[0] / 2, top)
    arcTo(right - corners[2], top, right, top + corners[3], -90f, 90f, false)
    arcTo(right - corners[4], bottom - corners[5], right, bottom, 0f, 90f, false)
    arcTo(left, bottom - corners[7], left + corners[6], bottom, 90f, 90f, false)
    arcTo(left, top, left + corners[0], top + corners[1], 180f, 90f, false)
    close()
}

/** Fits whole dashes around a closed line, or ends an open one in ink at both ends. Null draws a solid line. */
private fun dashes(length: Float, width: Float, round: Boolean, dotted: Boolean, closed: Boolean): DashPathEffect? {
    val thick = width >= 3f
    var dash = if (dotted) width else width * (if (thick) 2 else 3)
    var gap = if (dotted) width else width * (if (thick) 1 else 2)
    val least = 2 * dash + (if (closed) 2 else 1) * gap
    if (!round && length <= 2 * dash) return null
    if (!round && length <= least) {
        dash *= length / least
        gap *= length / least
    } else if (!dotted || round) {
        val count = floor((length + if (closed) 0f else gap) / (dash + gap)).coerceAtLeast(1f)
        fun space(n: Float) = (length - n * dash) / (if (closed) n else n - 1).coerceAtLeast(1f)
        val wide = space(count)
        val narrow = space(count + 1)
        gap = if (narrow <= 0f || abs(wide - gap) < abs(narrow - gap)) wide else narrow
        if (round) {
            // The caps draw the whole dot.
            gap += width - 0.01f
            dash = 0.01f
        }
    }
    return if (gap > 0f) DashPathEffect(floatArrayOf(dash, gap.coerceAtLeast(0.01f)), 0f) else null
}

/** Adds the part of the border that belongs to [side]. The cuts run through the corners. */
private fun Path.addSide(w: Float, h: Float, widths: FloatArray, inner: FloatArray, side: Int) {
    // A corner has the number of the side that starts at it.
    fun cut(corner: Int, inwards: Boolean, add: (Float, Float) -> Unit) {
        val left = corner == 0 || corner == 3
        val top = corner < 2
        val x = widths[if (left) 3 else 1]
        val y = widths[if (top) 0 else 2]
        val a = inner[2 * corner]
        val b = inner[2 * corner + 1]
        val curve = x * b + y * a
        val pixel = hypot(x, y).let { if (it > 0f) 1 / it else 0f }
        // The cut ends past the inner curve, but halfway to the opposite one, so that wide sides cannot overlap.
        var end = (if (curve > 0f) 1 + a * b / curve else 1f) + pixel
        if (x > 0f) end = minOf(end, 1 + (w - widths[1] - widths[3] + a - inner[2 * (corner xor 1)]) / 2 / x)
        if (y > 0f) end = minOf(end, 1 + (h - widths[0] - widths[2] + b - inner[2 * (3 - corner) + 1]) / 2 / y)
        val t = if (inwards) end else -pixel
        add(if (left) t * x else w - t * x, if (top) t * y else h - t * y)
    }
    cut(side, false, ::moveTo)
    cut(side, true, ::lineTo)
    cut((side + 1) and 3, true, ::lineTo)
    cut((side + 1) and 3, false, ::lineTo)
    close()
}
