package exact.android

import android.view.KeyEvent
import android.view.MotionEvent

internal fun GestureController.pressSample(canvas: ExactCanvasView, event: MotionEvent, index: Int, id: Int, detail: Int): String {
    val local = event.getX(index) / density to event.getY(index) / density
    val point = scene.tapPositions(longArrayOf(id.toLong()), canvasRoot, local.first, local.second, ::transformFor)
    val (x, y) = canvas.pagePoint(local.first, local.second)
    val release = "$x,$y,${event.heldKeys or event.pressFacts(index)},$detail"
    if (point.isEmpty()) return release
    return "$release,${Double.fromBits(point[1])},${Double.fromBits(point[2])}"
}

/** A point of this canvas in the page. A popover can own a smaller window. Both canvases share screen coordinates. */
internal fun ExactCanvasView.pagePoint(x: Float, y: Float): Pair<Float, Float> {
    val viewport = pressViewport ?: return x to y
    val origin = IntArray(2).also(::getLocationOnScreen)
    val base = IntArray(2).also(viewport::getLocationOnScreen)
    return x + (origin[0] - base[0]) / density to y + (origin[1] - base[1]) / density
}

/** A point of this canvas, in pixels, as a pointer record has it: in the box of a node, and in the page. */
internal fun ExactCanvasView.pointerPlace(id: Int, x: Float, y: Float): String {
    val (left, top) = x / density to y / density
    val local = scene.tapPositions(longArrayOf(id.toLong()), renderRootOverride, left, top, gestures::transformFor)
    val (pageX, pageY) = pagePoint(left, top)
    val box = if (local.isEmpty()) "$pageX,$pageY" else "${Double.fromBits(local[1])},${Double.fromBits(local[2])}"
    return "$box,$pageX,$pageY"
}

/** 0 for a mouse, 16 for a finger and 32 for a pen, beside [heldKeys]. */
internal fun MotionEvent.pointerType(index: Int) = when (getToolType(index)) {
    MotionEvent.TOOL_TYPE_MOUSE -> 0
    MotionEvent.TOOL_TYPE_STYLUS, MotionEvent.TOOL_TYPE_ERASER -> 32
    else -> 16
}

/** Shift, Control, Alt and Meta as bits 1, 2, 4 and 8. */
internal val MotionEvent.heldKeys: Int
    get() {
        var keys = 0
        if (metaState and KeyEvent.META_SHIFT_ON != 0) keys = keys or 1
        if (metaState and KeyEvent.META_CTRL_ON != 0) keys = keys or 2
        if (metaState and KeyEvent.META_ALT_ON != 0) keys = keys or 4
        if (metaState and KeyEvent.META_META_ON != 0) keys = keys or 8
        return keys
    }

// Track slop from touch-down, but project the lift in the canvas as it is now.
internal fun GestureController.liftPositions(event: MotionEvent, index: Int, chain: LongArray): LongArray? {
    if (chain.isEmpty()) return null
    val rows = scene.tapPositions(chain, canvasRoot, event.getX(index) / density, event.getY(index) / density, ::transformFor)
    // An empty buffer selects contact-space recognition. A detached or singular
    // target must instead fail the local projection.
    return if (rows.isEmpty()) longArrayOf(chain[0], Double.NaN.toBits(), Double.NaN.toBits()) else rows
}

// Follow the captured path even if the lift is outside the box or over another child.
internal fun SceneState.tapPositions(
    chain: LongArray, root: Int, xDp: Float, yDp: Float,
    transformFor: (Int) -> GestureController.TransformState?,
): LongArray {
    // Start at the deepest captured target still connected to this canvas.
    val path = ArrayList<SceneNode>()
    for (target in chain) {
        var id = target.toInt()
        while (id != 0 && path.size < MAX_SCENE_DEPTH) {
            val node = nodes[id] ?: break
            path.add(node)
            if (id == root) break
            id = node.parentId
        }
        val connected = if (root == 0) id == 0 else path.lastOrNull()?.id == root
        if (connected) break
        path.clear()
    }
    val positions = LongArray(chain.size * 3)
    var x = xDp
    var y = yDp
    var index = chain.lastIndex
    for (i in path.indices.reversed()) {
        val node = path[i]
        if (node.id != root) {
            x -= node.shownX + transforms.dx(node) + (columnOf(node.id)?.colX ?: 0f)
            y -= node.shownY + transforms.dy(node)
        }
        val gt = transformFor(node.id)
        if (gt != null && gt.hasNonIdentity()) {
            if (gt.collapsed) break
            gt.localPoint(x, y, node.shownWidth, gt.heightOr(node.shownHeight)) { nx, ny ->
                x = nx
                y = ny
            }
        }
        if (node.id.toLong() == chain[index]) {
            positions[index * 3] = chain[index]
            positions[index * 3 + 1] = x.toDouble().toBits()
            positions[index * 3 + 2] = y.toDouble().toBits()
            if (--index < 0) return positions
        }
        if (node.isScrollable) {
            x += node.scrollX
            y += shownScrollY(node)
        }
    }
    return positions.copyOfRange((index + 1) * 3, positions.size)
}
