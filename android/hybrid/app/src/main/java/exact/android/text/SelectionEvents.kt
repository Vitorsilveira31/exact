package exact.android

import android.graphics.Matrix
import android.graphics.Path
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.Region
import android.graphics.RegionIterator
import kotlin.math.roundToInt

internal const val SELECTION_EVENTS = true
private const val SELECTION_CHANGE = 44

/** The most boxes that the engine takes with one range. */
private const val MAX_BOXES = 256

internal fun selectionReports(canvas: ExactCanvasView) = SelectionReports(canvas)

/** Tells the app the selected range of a text when it changes (LLP 1258.001 D3.1). */
internal class SelectionReports(private val canvas: ExactCanvasView) {
    private var last: IntRange? = null

    /** Tell the app the [range] of [node], or that nothing in it is selected. */
    fun tell(scene: SceneState, node: SceneNode, range: IntRange?, toView: Matrix, clip: RectF, lines: () -> ShownLines?) {
        if (last == range) return
        last = range
        if (scene.nodes[node.id] !== node) return
        val record = buildString {
            append(range?.first ?: 0).append(' ').append(range?.last ?: 0).append(" none change")
            if (range != null) lines()?.let { boxes(it, range, toView, clip) }
            append('\n')
            if (range != null) append(scene.selectableText(node), range.first, range.last)
        }
        canvas.commitGesture(node.id, SELECTION_CHANGE, record)
    }

    /** The visible boxes of the highlight on each line, no wider than the line, in dp of the canvas. */
    private fun StringBuilder.boxes(lines: ShownLines, range: IntRange, toView: Matrix, clip: RectF) {
        val path = Path().also { lines.highlight(range.first, range.last, it) }
        val bounds = RectF().also { path.computeBounds(it, true) }
        val line = RectF()
        val part = Region()
        val box = Rect()
        val shown = RectF()
        var count = 0
        for (index in lines.lines(range.first, range.last)) {
            if (count == MAX_BOXES) break
            lines.line(index, line)
            if (line.bottom <= bounds.top || line.top >= bounds.bottom || line.isEmpty) continue
            val strip = Region(line.left.roundToInt(), line.top.roundToInt(), line.right.roundToInt(), line.bottom.roundToInt())
            if (part.setPath(path, strip)) {
                val pieces = RegionIterator(part)
                while (pieces.next(box) && count < MAX_BOXES) {
                    shown.set(box.left.toFloat(), box.top.toFloat(), box.right.toFloat(), box.bottom.toFloat())
                    toView.mapRect(shown)
                    if (!shown.intersect(clip)) continue
                    for (edge in floatArrayOf(shown.left, shown.top, shown.width(), shown.height())) append(' ').append(edge / canvas.density)
                    count++
                }
            }
        }
    }
}
