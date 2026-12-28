@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import java.nio.ByteBuffer

internal const val BORDER_PATTERNS = false
typealias BorderHost = ShadowHost
internal typealias BorderStroke = Paint

internal fun SceneState.borderPattern(node: SceneNode) = 0
internal fun SceneState.removeBorderPattern(node: SceneNode) {}
internal fun SceneState.readBorderPattern(node: SceneNode, buf: ByteBuffer) {}
internal var Paint.patterns
    get() = 0
    set(value) {}
internal fun drawBorderPatterns(
    canvas: Canvas, w: Float, h: Float, widths: FloatArray, inks: IntArray, radii: FloatArray?,
    ring: BoxPath, stroke: BorderStroke, fill: Paint,
) = false
