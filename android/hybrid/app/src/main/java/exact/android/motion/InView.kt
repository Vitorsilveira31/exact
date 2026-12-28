package exact.android

import android.graphics.Canvas
import android.graphics.ColorFilter
import android.graphics.PixelFormat
import android.graphics.RenderNode
import android.graphics.drawable.Drawable
import android.view.ViewGroup

import kotlin.math.max
import kotlin.math.min

/** Test the element and what is around it, up to the page or the dialog that holds it. */
internal inline fun SceneState.anyAbove(node: SceneNode, test: (SceneNode) -> Boolean): Boolean {
    var at: SceneNode? = node
    while (at != null) {
        if (test(at)) return true
        at = if (at.isDialogRoot) null else nodeById(at.parentId)
    }
    return false
}

/** The top left corner of the element in the window, in dp. */
internal fun SceneState.origin(node: SceneNode): FloatArray {
    var x = 0f
    var y = 0f
    anyAbove(node) {
        if (it !== node && it.isScrollable) {
            x -= it.scrollX
            y -= shownScrollY(it)
        }
        x += it.shownX + transforms.dx(it) + (columnOf(it.id)?.colX ?: 0f)
        y += it.shownY + transforms.dy(it)
        false
    }
    return floatArrayOf(x, y)
}

/** Whether the box hides what lies outside it. The root ends at the edges of the window. */
internal inline val SceneNode.cutsContent get() = isScrollable || clipEnabled || parentId == 0 || isDialogRoot

/** Whether the boxes that clip the element leave any of it in view. */
internal fun SceneState.isInView(node: SceneNode, x: Float, y: Float): Boolean {
    var left = x
    var top = y
    var right = x + node.shownWidth
    var bottom = y + node.shownHeight
    anyAbove(node) {
        if (it !== node && it.cutsContent) {
            val (boxX, boxY) = origin(it)
            left = max(left, boxX)
            top = max(top, boxY)
            right = min(right, boxX + it.shownWidth)
            bottom = min(bottom, boxY + it.shownHeight)
        }
        false
    }
    return right - left >= 1f && bottom - top >= 1f
}

/** Draws over the fields of a page, which are views above its canvas. */
internal class RaisedLayer(
    private val page: ViewGroup, private val canvasView: ExactCanvasView, private val content: (Canvas) -> Unit,
) : Drawable() {
    /** What the canvas drew last. A new recording shows without another drawing of the page. */
    private val picture = RenderNode("raised")

    fun record() {
        picture.setPosition(0, 0, canvasView.width, canvasView.height)
        try {
            content(picture.beginRecording())
        } finally {
            picture.endRecording()
        }
    }

    fun lower() = page.overlay.remove(this)

    override fun draw(canvas: Canvas) {
        canvas.save()
        canvas.translate(canvasView.x, canvasView.y)
        if (canvas.isHardwareAccelerated) canvas.drawRenderNode(picture) else content(canvas)
        canvas.restore()
    }

    override fun setAlpha(alpha: Int) {}
    override fun setColorFilter(filter: ColorFilter?) {}
    @Deprecated("Deprecated in Java")
    override fun getOpacity() = PixelFormat.TRANSLUCENT
}

/** Put a layer with this content over the fields around the canvas. */
internal fun ExactCanvasView.raise(content: (Canvas) -> Unit): RaisedLayer? {
    val page = parent as? ViewGroup ?: return null
    return RaisedLayer(page, this, content).also {
        page.overlay.add(it)
        page.invalidate()
    }
}
