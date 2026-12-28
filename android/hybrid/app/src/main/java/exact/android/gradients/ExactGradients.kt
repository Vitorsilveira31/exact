package exact.android

import android.graphics.Canvas
import android.graphics.LinearGradient
import android.graphics.Paint
import android.graphics.Shader
import java.nio.ByteBuffer

internal const val EXACT_GRADIENTS_ENABLED: Boolean = true

/** One ramp, with coordinates expressed as fractions of the box. */
internal open class GradientLine(buf: ByteBuffer, countMask: Int = 0xFF) {
    val startX: Float
    val startY: Float
    val endX: Float
    val endY: Float
    val header: Int
    val positions: FloatArray
    val colors: IntArray

    init {
        check(buf.remaining() >= 17) { "truncated EXGR layer" }
        startX = readFinite(buf)
        startY = readFinite(buf)
        endX = readFinite(buf)
        endY = readFinite(buf)
        header = buf.get().toInt() and 0xFF
        val count = header and countMask
        check(count in 2..16) { "invalid EXGR stop count $count" }
        check(buf.remaining() >= count * 8) { "truncated EXGR stops: count=$count remaining=${buf.remaining()}" }
        positions = FloatArray(count)
        colors = IntArray(count)
        var prevAt = 0f
        for (s in 0 until count) {
            val at = readFinite(buf)
            check(at in prevAt..1f) { "invalid EXGR stop position $at (prev=$prevAt)" }
            prevAt = at
            positions[s] = at
            colors[s] = buf.int
        }
    }

    private fun readFinite(buf: ByteBuffer): Float {
        val v = buf.float
        check(v.isFinite()) { "non-finite EXGR gradient value" }
        return v
    }

    val painted = colors.any { (it ushr 24) != 0 }
    val isOpaque = colors.all { (it ushr 24) == 0xFF }

    fun sameSpec(other: GradientLine): Boolean =
        header == other.header &&
            startX == other.startX &&
            startY == other.startY &&
            endX == other.endX &&
            endY == other.endY &&
            positions.contentEquals(other.positions) &&
            colors.contentEquals(other.colors)

    fun shader(w: Float, h: Float): Shader =
        LinearGradient(startX * w, startY * h, endX * w, endY * h, colors, positions, Shader.TileMode.CLAMP)

    /** The colour at the top of the box, where [y] is 0, or at its bottom, where it is 1. */
    fun edgeColor(surface: Int, y: Float): Int =
        over(if ((y == 1f) == (endY < startY)) colors.first() else colors.last(), surface)

    protected fun over(top: Int, below: Int): Int {
        val alpha = top ushr 24
        fun mix(shift: Int) =
            (((top ushr shift and 0xFF) * alpha + (below ushr shift and 0xFF) * (255 - alpha)) / 255) shl shift
        return (0xFF shl 24) or mix(16) or mix(8) or mix(0)
    }
}

/** A scene keeps one shader per gradient background at its last painted size. */
internal class ExactGradients {
    internal class Entry(buf: ByteBuffer) : GradientSpec(buf) {
        var cachedShader: Shader? = null
        var cachedW: Float = -1f
        var cachedH: Float = -1f

        fun changesCoverage(previous: Entry?): Boolean =
            isOpaque != (previous?.isOpaque == true) || painted != (previous?.painted == true)

        fun shaderFor(wPx: Float, hPx: Float): Shader {
            val existing = cachedShader
            if (existing != null && cachedW == wPx && cachedH == hPx) return existing
            val created = shader(wPx, hPx)
            cachedShader = created
            cachedW = wPx
            cachedH = hPx
            return created
        }
    }

    private var entries = HashMap<Int, Entry>(16)
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.FILL }

    fun clear() {
        entries.clear()
        paint.shader = null
    }

    fun removeNode(id: Int) {
        entries.remove(id)
    }

    fun hasGradient(id: Int): Boolean = entries.isNotEmpty() && entries.containsKey(id)

    fun backdrop(id: Int): BackdropGradient? = if (entries.isEmpty()) null else entries[id]?.takeIf { it.painted }

    fun isOpaque(id: Int): Boolean = entries.isNotEmpty() && entries[id]?.isOpaque == true

    fun isPainted(id: Int): Boolean = entries.isNotEmpty() && entries[id]?.painted == true

    /** The colour at the bottom of a node on [surface], which is opaque or transparent. */
    fun bottomColor(id: Int, surface: Int): Int = edgeColor(id, surface, 1f)

    /** The colour at the top of a node, on the same surface. */
    fun topColor(id: Int, surface: Int): Int = edgeColor(id, surface, 0f)

    private fun edgeColor(id: Int, surface: Int, y: Float): Int {
        val entry = entries[id] ?: return surface
        if (surface == 0 && !entry.isOpaque) return surface
        return entry.edgeColor(surface, y)
    }

    /** Goes on with the gradient of [node], from [above] pixels over it to [end], both from its top. */
    fun drawBeyond(canvas: Canvas, node: SceneNode, density: Float, above: Int, end: Int) {
        val width = node.width * density
        val height = node.height * density
        if (above <= 0 && end <= height) return
        val paint = paintFor(node.id, width, height) ?: return
        // An opaque gradient can lie under the node, and fills its round corners and its cut last row.
        val under = isOpaque(node.id)
        val y = node.radiiY
        val upper = if (under) maxOf(y?.get(0) ?: node.radiusTL, y?.get(1) ?: node.radiusTR) * density else 0f
        val lower = if (under) maxOf(y?.get(3) ?: node.radiusBL, y?.get(2) ?: node.radiusBR) * density + 1f else 0f
        if (above > 0) canvas.drawRect(0f, -above.toFloat(), width, upper, paint)
        if (end > height) canvas.drawRect(0f, height - lower, width, end.toFloat(), paint)
        paint.shader = null
    }

    internal fun paintFor(id: Int, wPx: Float, hPx: Float): Paint? {
        if (entries.isEmpty() || wPx <= 0f || hPx <= 0f) return null
        val entry = entries[id] ?: return null
        paint.shader = entry.shaderFor(wPx, hPx)
        return paint
    }

    // A whole scene can reuse unchanged shaders. An omitted table means it has no gradients.
    fun applyTail(buf: ByteBuffer, scene: SceneState, whole: Boolean): Boolean {
        if (buf.remaining() < 4 || buf.getInt(buf.position()) != GRADIENT_TAIL_MAGIC) {
            if (whole) clear()
            return false
        }
        buf.int
        check(buf.remaining() >= 9) { "truncated EXGR gradient tail header" }
        val flags = buf.get().toInt() and 0xFF
        check(flags == (if (whole) 1 else 0)) { "invalid EXGR flags $flags for whole=$whole" }
        val remCount = buf.int
        check(remCount >= 0 && remCount <= buf.remaining() / 4) {
            "truncated EXGR removals: count=$remCount remaining=${buf.remaining()}"
        }
        val removed = IntArray(remCount) { buf.int }
        check(buf.remaining() >= 4) { "truncated EXGR upsert count" }
        val upsertCount = buf.int
        check(upsertCount >= 0 && upsertCount <= buf.remaining() / MIN_UPSERT_BYTES) {
            "truncated EXGR upserts: count=$upsertCount remaining=${buf.remaining()}"
        }
        val upsertIds = IntArray(upsertCount)
        val upsertEntries = arrayOfNulls<Entry>(upsertCount)
        for (i in 0 until upsertCount) {
            check(buf.remaining() >= 4) { "truncated EXGR upsert at index $i" }
            upsertIds[i] = buf.int
            upsertEntries[i] = Entry(buf)
        }

        val next = if (whole) HashMap<Int, Entry>(upsertCount) else entries
        var changed = false
        var coverageChanged = false
        for (id in removed) {
            val prev = next.remove(id) ?: continue
            changed = true
            scene.markEnclosingRowDirty(id)
            if (prev.painted) coverageChanged = true
        }
        for (i in 0 until upsertCount) {
            val id = upsertIds[i]
            val incoming = upsertEntries[i]!!
            val prev = entries[id]
            if (prev != null && prev.sameSpec(incoming)) {
                if (whole) next[id] = prev
            } else {
                changed = true
                next[id] = incoming
                scene.markEnclosingRowDirty(id)
                if (incoming.changesCoverage(prev)) coverageChanged = true
            }
        }
        entries = next
        if (coverageChanged && scene.trackAccessibilityChanges) {
            scene.axTopologyChanged = true
        }
        // A stop change can repaint a native backdrop without changing accessibility.
        return changed
    }

    private companion object {
        const val GRADIENT_TAIL_MAGIC = 0x45584752
        const val MIN_UPSERT_BYTES = 4 + 16 + 1 + 2 * 8
    }
}

internal typealias BackdropGradient = ExactGradients.Entry

internal inline fun BackdropGradient.withPaint(paint: Paint, w: Float, h: Float, draw: () -> Unit) {
    paint.color = android.graphics.Color.WHITE
    paint.shader = shaderFor(w, h)
    try {
        draw()
    } finally {
        paint.shader = null
    }
}
