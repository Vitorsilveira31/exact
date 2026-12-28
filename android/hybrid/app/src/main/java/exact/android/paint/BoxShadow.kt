package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PorterDuff
import android.graphics.PorterDuffColorFilter
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.roundToInt

internal const val BOX_SHADOWS = true

open class ShadowHost : StatusHost() {
    internal data class Shadow(
        val tag: Int, val dx: Float, val dy: Float, val blur: Float, val spread: Float, val color: Int,
    ) {
        val tint = if (tag == 0x82 && blur == 0f) PorterDuffColorFilter(color, PorterDuff.Mode.SRC_IN) else null
        val inset get() = tag == 0x81
        // CSS sigma is half the blur length. Android uses radius / sqrt(3) + 0.5.
        fun radius(density: Float) = ((blur * density - 1f) * 0.8660254f).coerceAtLeast(0.01f)
    }
    internal fun glyphShadow(node: SceneNode) = shadows[node]?.lastOrNull()?.takeIf { it.tag == 0x82 }

    private val shadows = HashMap<SceneNode, List<Shadow>>()
    private val branches = HashSet<SceneNode>()
    internal var shadowOutset = 0f
    private var shadowsChanged = false
    private var brush: Paint? = null

    internal fun castsShadow(node: SceneNode) = node in shadows
    internal fun shadowBranch(node: SceneNode) = node in branches

    internal fun removeShadow(node: SceneNode) {
        if (shadows.remove(node) != null) shadowsChanged = true
    }

    internal fun SceneState.readShadow(node: SceneNode, buf: ByteBuffer) {
        var next: ArrayList<Shadow>? = null
        // Outer and inset layers precede the optional glyph shadow.
        while ((buf.get(buf.position()).toInt() and 255) in 0x80..0x82) {
            val layer = Shadow(buf.get().toInt() and 255, buf.float, buf.float, buf.float, buf.float, buf.int)
            next = (next ?: ArrayList(1)).apply { add(layer) }
        }
        if (next == shadows[node]) return
        if (next == null) shadows.remove(node) else shadows[node] = next
        shadowsChanged = true
        markEnclosingRowDirty(node.id)
    }

    // A bounded RenderNode or alpha layer would cut off ink outside the face.
    internal fun SceneState.indexShadows(moved: Boolean) {
        if (!shadowsChanged && !moved) return
        shadowsChanged = false
        branches.clear()
        shadowOutset = 0f
        for ((box, layers) in shadows) {
            var outer = false
            for (s in layers) {
                if (s.inset) continue
                outer = true
                // Keep scroll culling conservative even for a shadow offset past its caster.
                val offset = maxOf(abs(s.dx), abs(s.dy))
                shadowOutset = maxOf(shadowOutset, offset + s.spread.coerceAtLeast(0f) + 2 * s.blur)
            }
            if (!outer) continue

            var n = box
            while (branches.add(n)) {
                n = nodeById(n.parentId) ?: break
                if (n.isScrollable && (!SCROLL_CLIP || n.clipPastX + n.clipPastY == 0f)) break
            }
        }
    }

    // Outer layers go under the background and inset ones over it.
    // TextureView and native overlays apply both alpha samples outside the canvas, so they pass [overlay].
    internal fun drawShadow(
        canvas: Canvas, p: CanvasPrimitives, n: SceneNode, w: Float, h: Float, overlay: GestureController?,
        inset: Boolean = false,
    ) {
        val layers = shadows[n] ?: return
        val opacity = if (overlay == null) 1f else overlay.transformFor(n.id).drawnOpacity(n.opacity)
        // The first layer is on top.
        for (i in layers.indices.reversed()) {
            val layer = layers[i]
            if (layer.tag != 0x82 && layer.inset == inset) drawLayer(canvas, p, n, layer, w, h, opacity)
        }
    }

    private fun drawLayer(canvas: Canvas, p: CanvasPrimitives, n: SceneNode, s: Shadow, w: Float, h: Float, opacity: Float) {
        val alpha = ((s.color ushr 24) * opacity).roundToInt()
        if (alpha == 0) return
        // An inset layer falls from the padding edge, and its spread narrows the opening.
        val unit = if (s.inset) p.density else 0f
        val left = n.borderLeft * unit
        val top = n.borderTop * unit
        val right = w - n.borderRight * unit
        val bottom = h - n.borderBottom * unit
        if (right <= left || bottom <= top) return
        val spread = if (s.inset) -s.spread * p.density else s.spread * p.density
        val open = right - left + 2 * spread > 0 && bottom - top + 2 * spread > 0
        if (!open && !s.inset) return

        val color = (alpha shl 24) or (s.color and 0xffffff)
        val x = s.dx * p.density
        val y = s.dy * p.density
        val edge = abs(x) + abs(y) + abs(spread) + 2 * s.blur * p.density + 1f
        val save = canvas.save()
        val path = p.roundPath(n, w, h)
        if (s.inset) canvas.clipPath(path) else canvas.clipOutPath(path)
        if (s.inset || spread != 0f) {
            val radii = p.outerRadii(n)
            insetRadii(radii, w, h, top, w - right, h - bottom, left)
            if (s.inset) {
                path.setInnerBox(left, top, right, bottom, radii)
                canvas.clipPath(path)
            }
            path.rewind()
            if (s.inset) {
                // The shape is a frame. Its outer edge stays out of sight, blur included.
                path.addRect(left - edge, top - edge, right + edge, bottom + edge, Path.Direction.CW)
            }
            for (i in radii.indices) {
                // CSS Backgrounds 3 §6.1.1 tapers spread at small corners after fitting.
                val r = radii[i]
                val t = if (r < spread) 1f - r / spread else 0f
                radii[i] = (r + spread * (1f - t * t * t)).coerceAtLeast(0f)
            }
            if (open && s.inset) {
                path.subtractInnerBox(left - spread, top - spread, right + spread, bottom + spread, radii)
            } else if (open) {
                path.addRoundRect(left - spread, top - spread, right + spread, bottom + spread, radii, Path.Direction.CW)
            }
        }
        val paint = brush ?: Paint(Paint.ANTI_ALIAS_FLAG).also { brush = it }
        paint.color = color
        if (s.blur > 0f) {
            // Android 10 takes an opaque shadow's alpha from the caster. Keep the caster
            // outside the clip, or its antialiased edge shows along a rounded face.
            val shift = w + 2 * edge
            canvas.clipRect(-edge, -edge, w + edge, h + edge)
            path.offset(shift, 0f)
            paint.setShadowLayer(s.radius(p.density), x - shift, y, color)
        } else {
            paint.clearShadowLayer()
            path.offset(x, y)
        }
        canvas.drawPath(path, paint)
        canvas.restoreToCount(save)
    }
}

internal inline fun SceneState?.drawInk(
    node: SceneNode, canvas: Canvas, paint: Paint, density: Float, draw: () -> Unit,
) {
    val shadow = this?.glyphShadow(node) ?: return draw()
    val dx = shadow.dx * density
    val dy = shadow.dy * density
    // A zero radius disables Android's shadow layer.
    if (shadow.blur == 0f) {
        // A span sets its own colour after the layout has copied the paint.
        val filter = paint.colorFilter
        val save = canvas.save()
        canvas.translate(dx, dy)
        paint.colorFilter = shadow.tint
        draw()
        paint.colorFilter = filter
        canvas.restoreToCount(save)
        draw()
    } else {
        paint.setShadowLayer(shadow.radius(density), dx, dy, shadow.color)
        draw()
        paint.clearShadowLayer()
    }
}
