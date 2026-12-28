package exact.android

import android.graphics.Canvas
import android.text.TextPaint
import java.util.TreeMap

internal const val INLINE_PARAGRAPHS = false
internal typealias PlanTextMeasurer = TextMeasurer

internal inline fun CharSequence.visitInlinePaints(start: Int, end: Int, visit: (TextPaint, Int, Int) -> Unit) = false
internal inline fun CharSequence.hasInlineGap() = false
internal inline fun CharSequence.inlinePaintAt(at: Int): TextPaint? = null
internal inline fun CharSequence.nextInlineChange(at: Int) = length

internal inline fun SceneState.textRuns(
    node: SceneNode, accessible: Boolean, background: Int = 0, visit: (SceneNode, Int) -> Unit,
) {}

internal fun SceneState.paragraphText(node: SceneNode, accessible: Boolean): String = node.text

internal fun CanvasPrimitives.drawParagraph(
    canvas: Canvas?, scene: SceneState, node: SceneNode, width: Float, ink: Int, view: ExactCanvasView? = null,
) {}

internal fun SceneState.runBackgrounds(paragraph: SceneNode): TreeMap<Int, Int>? = null

internal fun SceneState.runInks(paragraph: SceneNode, ink: Int): TreeMap<Int, Int>? = null
