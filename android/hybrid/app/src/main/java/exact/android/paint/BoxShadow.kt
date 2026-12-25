package exact.android

import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.roundToInt

internal const val BOX_SHADOWS = true

open class ShadowHost : StatusHost() {
    private data class Shadow(
        val inset: Boolean, val dx: Float, val dy: Float, val blur: Float, val spread: Float, val color: Int,
    )
    private val shadows = HashMap<SceneNode, List<Shadow>>()
    private val branches = HashSet<SceneNode>()
    internal var shadowOutset = 0f
    private var changed = false
    private var brush: Paint? = null

    internal fun castsShadow(node: SceneNode) = node in shadows
    internal fun shadowBranch(node: SceneNode) = node in branches

    internal fun removeShadow(node: SceneNode) {
        if (shadows.remove(node) != null) changed = true
    }

    internal fun SceneState.readShadow(node: SceneNode, buf: ByteBuffer) {
        var next: ArrayList<Shadow>? = null
        // 0x80 starts an outer layer and 0x81 an inset one. The field tag that ends the list is smaller.
        while (buf.get(buf.position()).toInt() and 0xfe == 0x80) {
            val inset = buf.get().toInt() and 1 != 0
            val layer = Shadow(inset, buf.float, buf.float, buf.float, buf.float, buf.int)
            next = (next ?: ArrayList(1)).apply { add(layer) }
        }
        if (next == shadows[node]) return
        if (next == null) shadows.remove(node) else shadows[node] = next
        changed = true
        markEnclosingRowDirty(node.id)
    }

    // A bounded RenderNode or alpha layer would cut off ink outside the face.
    internal fun SceneState.indexShadows(moved: Boolean) {
        if (!changed && !moved) return
        changed = false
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
                if (n.isScrollable) break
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
        val opacity = if (overlay == null) 1f else n.opacity * (overlay.transformFor(n.id)?.opacity ?: 1f)
        // The first layer is on top.
        for (i in layers.indices.reversed()) if (layers[i].inset == inset) drawLayer(canvas, p, n, layers[i], w, h, opacity)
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
        val save = canvas.save()
        val path = p.roundPath(n, w, h)
        if (s.inset) canvas.clipPath(path) else canvas.clipOutPath(path)
        if (s.inset || spread != 0f) {
            val radii = p.outerRadii(n)
            insetRadii(radii, w, h, top, w - right, h - bottom, left)
            path.rewind()
            if (s.inset) {
                path.addRoundRect(left, top, right, bottom, radii, Path.Direction.CW)
                canvas.clipPath(path)
                path.rewind()
                // The shape is a frame. Its outer edge stays out of sight, blur included.
                val edge = abs(x) + abs(y) + abs(spread) + 2 * s.blur * p.density + 1f
                path.addRect(left - edge, top - edge, right + edge, bottom + edge, Path.Direction.CW)
            }
            for (i in radii.indices) {
                // CSS Backgrounds 3 §6.1.1 tapers spread at small corners after fitting.
                val r = radii[i]
                val t = if (r < spread) 1f - r / spread else 0f
                radii[i] = (r + spread * (1f - t * t * t)).coerceAtLeast(0f)
            }
            if (open) path.addRoundRect(
                left - spread, top - spread, right + spread, bottom + spread, radii,
                if (s.inset) Path.Direction.CCW else Path.Direction.CW,
            )
        }
        val paint = brush ?: Paint(Paint.ANTI_ALIAS_FLAG).also { brush = it }
        if (s.blur > 0f) {
            // Match CSS sigma (half the blur length) to Android's radius / sqrt(3) + 0.5.
            paint.color = Color.TRANSPARENT
            paint.setShadowLayer(((s.blur * p.density - 1f) * 0.8660254f).coerceAtLeast(0.01f), x, y, color)
        } else {
            paint.clearShadowLayer()
            paint.color = color
            path.offset(x, y)
        }
        canvas.drawPath(path, paint)
        canvas.restoreToCount(save)
    }
}
