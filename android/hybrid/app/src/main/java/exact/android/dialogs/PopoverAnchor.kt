package exact.android

import android.graphics.Rect
import android.os.Build
import android.view.Gravity
import android.view.WindowManager
import kotlin.math.roundToInt

internal const val POPOVER_ANCHORS = true

/**
 * Move each popover with a `position-anchor` to its box. While the box does not show, and with a
 * `position-area` alone, the popover stands at its button. It stands in the middle of the window
 * while neither shows.
 */
internal fun ExactDialogHost.placePopovers(insets: ExactWindowInsets) {
    for (record in presented.values) {
        val place = record.spec.place?.takeUnless { it.box == HOLD } ?: continue
        val window = record.dialog.window ?: continue
        val app = activity.window.decorView
        val whole = Rect(0, 0, app.width, app.height)
        val page = insets.current
        fun px(value: Float) = (value * insets.density).roundToInt()
        val free = Rect(px(page.left), px(page.top), px(page.width - page.right), px(page.height - maxOf(page.bottom, page.keyboard)))
        val (width, height) = record.lastCardW to record.lastCardH
        val atPoint = place.box == POINT
        val box = if (atPoint) pressedPoint(place) else shownBox(place.box, whole) ?: shownBox(place.button, whole)
        val area = when {
            !atPoint -> place.area
            (hostCanvas().scene.nodes[record.spec.node]?.flags ?: 0) and FLAG_LAYOUT_RTL != 0 -> BELOW_LEFT
            else -> BELOW_RIGHT
        }
        val at = box?.let { placeBeside(area, it, width, height, free) }
            ?: intArrayOf((free.left + free.right - width) / 2, (free.top + free.bottom - height) / 2)
        val now = window.attributes
        if (now.gravity == TOP_LEFT && now.x == at[0] && now.y == at[1]) continue
        window.attributes = now.apply {
            fillWindow()
            gravity = TOP_LEFT
            x = at[0]
            y = at[1]
        }
    }
}

/** What the session sends for a box that leaves in the press that closes its popover. */
private const val HOLD = -1

/** What the session sends for a menu that a finger asked for. Two page coordinates follow. */
private const val POINT = -2

/** `bottom span-right` and `bottom span-left`, as `anchors::area` writes them. */
private const val BELOW_RIGHT = 2 or (4 shl 3)
private const val BELOW_LEFT = 2 or (3 shl 3)

/** The point that was pressed, in the app's window. */
private fun ExactDialogHost.pressedPoint(place: ExactDialogHost.PopoverPlace): Rect {
    val page = hostCanvas()
    val origin = IntArray(2).also(page::getLocationOnScreen)
    val window = IntArray(2).also(activity.window.decorView::getLocationOnScreen)
    val x = (Float.fromBits(place.button) * page.density).roundToInt() + origin[0] - window[0]
    val y = (Float.fromBits(place.area) * page.density).roundToInt() + origin[1] - window[1]
    return Rect(x, y, x, y)
}

private const val TOP_LEFT = Gravity.TOP or Gravity.LEFT

/** Count the position from the corner of the app's window, bars and cutouts included. */
@Suppress("DEPRECATION")
private fun WindowManager.LayoutParams.fillWindow() {
    if (Build.VERSION.SDK_INT >= 30) {
        fitInsetsTypes = 0
        layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
    } else {
        flags = flags or WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
        layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
    }
}

/** A node's box in the app's window, while some of it shows. */
private fun ExactDialogHost.shownBox(id: Int, whole: Rect): Rect? {
    val page = hostCanvas()
    val node = page.scene.nodes[id] ?: return null
    val canvas = sheetCanvasFor(node) ?: page
    val place = FieldPlacement(turns = true)
    if (!place.resolve(page.scene, node, canvas.renderRootOverride, canvas.density, canvas.gestures::transformFor)) return null
    val origin = IntArray(2).also(canvas::getLocationOnScreen)
    val window = IntArray(2).also(activity.window.decorView::getLocationOnScreen)
    val (dx, dy) = origin[0] - window[0] to origin[1] - window[1]
    // Under the keyboard a box still counts as shown.
    val seen = Rect(whole).apply { offset(-dx, -dy) }
    return place.shownBox(node, canvas.density, seen)?.apply { offset(dx, dy) }
}

/** The whole box in pixels, or null while the ports around it show none of it inside [seen]. */
internal fun FieldPlacement.shownBox(node: SceneNode, density: Float, seen: Rect): Rect? {
    if (alpha <= 0f || right <= left || bottom <= top) return null
    fun box(left: Float, top: Float, right: Float, bottom: Float) = around(left, top, right, bottom).run {
        Rect(
            (this.left * density).roundToInt(), (this.top * density).roundToInt(),
            (this.right * density).roundToInt(), (this.bottom * density).roundToInt(),
        )
    }
    val part = box(left, top, right, bottom)
    if (part.right <= seen.left || part.left >= seen.right || part.bottom <= seen.top || part.top >= seen.bottom) return null
    return box(0f, 0f, node.shownWidth, node.shownHeight)
}

/**
 * The left and top of a popover in an [area] that `anchors::area` in the engine wrote. It takes the
 * other side of [box] where only that one has room, then moves inside [free].
 */
internal fun placeBeside(area: Int, box: Rect, width: Int, height: Int, free: Rect): IntArray {
    val side = area and 7
    val cross = area shr 3
    fun beside(before: Boolean, start: Int, end: Int, size: Int, min: Int, max: Int): Int {
        val first = start - size
        return if (before && first >= min || end + size - max > maxOf(min - first, 0)) first else end
    }
    fun along(start: Int, end: Int, size: Int) = when (cross) {
        1, 3 -> end - size
        2, 4 -> start
        else -> (start + end - size) / 2
    }
    val sideways = if (side > 2) side else if (cross > 4) cross - 4 else 0
    val x = if (sideways != 0) {
        beside(sideways == 3, box.left, box.right, width, free.left, free.right)
    } else {
        along(box.left, box.right, width)
    }
    val y = if (side == 1 || side == 2) {
        beside(side == 1, box.top, box.bottom, height, free.top, free.bottom)
    } else {
        along(box.top, box.bottom, height)
    }
    return intArrayOf(
        x.coerceIn(free.left, maxOf(free.left, free.right - width)),
        y.coerceIn(free.top, maxOf(free.top, free.bottom - height)),
    )
}
