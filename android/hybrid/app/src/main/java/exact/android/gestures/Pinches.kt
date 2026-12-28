package exact.android

import android.view.View

internal const val PINCHES = true

private const val PINCH = 77
private const val PINCH_RELEASE = 78

/** A gesture measures from its anchor in the canvas. The app hears the midpoint of a pinch in the page. */
internal fun pinchInPage(kind: Int, sample: String, canvas: View, anchorX: Float, anchorY: Float): String {
    if (kind != PINCH && kind != PINCH_RELEASE) return sample
    val (scale, x, y) = sample.split(',')
    val (pageX, pageY) = (canvas as ExactCanvasView).pagePoint(x.toFloat() + anchorX, y.toFloat() + anchorY)
    return "$scale,$pageX,$pageY"
}
