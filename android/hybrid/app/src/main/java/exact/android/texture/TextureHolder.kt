package exact.android

import android.graphics.Canvas
import android.graphics.Path
import android.view.TextureView
import android.view.View
import android.widget.FrameLayout

/** The page draws the texture at its node, with the same clips and order as other page content. */
internal open class TextureHolder(val texture: TextureView, private val page: View) : FrameLayout(page.context) {
    init {
        addView(texture)
    }

    override fun dispatchDraw(canvas: Canvas) {}

    override fun onDescendantInvalidated(child: View, target: View) = page.invalidate()
}

/** Keep the ancestor clip and restore it before painting the next sibling. */
internal inline fun Canvas.drawPageTexture(corners: Path?, draw: () -> Unit) {
    val save = save()
    if (corners != null) clipPath(corners)
    draw()
    restoreToCount(save)
}
