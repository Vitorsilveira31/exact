package exact.android

import android.content.Context
import android.graphics.Rect
import android.os.IBinder
import android.view.MotionEvent
import android.view.View
import android.view.ViewConfiguration
import android.view.accessibility.AccessibilityNodeInfo
import exact.android.power.WINDOW_REQUESTS
import exact.android.power.secureNewWindow
import java.nio.ByteBuffer
import kotlin.math.roundToInt

internal const val INTEREST = true

open class InterestNode : DescribedNode() {
    internal var hintId = 0
}

internal val SceneNode.hasHint get() = hintId != 0

internal fun SceneNode.readInterest(buf: ByteBuffer) {
    hintId = if (buf.get(buf.position()).toInt() == 0x2d) {
        buf.get()
        buf.int
    } else 0
}

internal fun SceneNode.forgetInterest() {
    hintId = 0
}

// Read the mounted popover on demand. A change of its text need not revise the button.
internal fun SceneState.hint(node: SceneNode): String? =
    if (node.hintId == 0) null else wordsOf(node.hintId).trim().ifEmpty { null }

/** The runs of a paragraph follow each other. Separate elements have a space between them. */
private fun SceneState.wordsOf(id: Int): String {
    val part = nodes[id] ?: return ""
    if (part.isCovered || part.opacity <= 0f) return ""
    val parts = part.children.map(::wordsOf)
    return part.text + if (part.kind == KIND_TEXT) parts.joinToString("") else parts.filter(String::isNotBlank).joinToString(" ")
}

internal fun SceneState.spokenHint(node: SceneNode): CharSequence? {
    val words = hint(node) ?: return null
    return if (TEXT_LANGUAGE) nodes.getValue(node.hintId).spoken(words) else words
}

/** Give a screen reader the hint only when the control has no description. */
internal fun SceneState.describeHint(info: AccessibilityNodeInfo, node: SceneNode) {
    if (info.tooltipText == null) info.tooltipText = spokenHint(node)
}

abstract class InterestCanvas(context: Context) : SurfaceCanvas(context) {
    // A hold waiting to open or a lifted hint waiting to leave.
    internal var pendingHint: Runnable? = null
    internal var hintAnchor: HintAnchor? = null
}

/**
 * An invisible box over an element. Android shows a tooltip beside the view that has the text, and
 * the canvas is one view for the whole page. The window offers the box the mouse by itself.
 */
internal class HintAnchor(context: Context, val node: SceneNode, val place: Rect, words: String) : View(context) {
    private val token = node.inputIdentity()
    val isMounted get() = node.inputToken === token

    init {
        importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
        tooltipText = words
    }

    /** Android asks for it to open the tooltip's window, which draws after this message and the next. */
    override fun getApplicationWindowToken(): IBinder? {
        if (WINDOW_REQUESTS) post { context.secureNewWindow() }
        return super.getApplicationWindowToken()
    }

    // A view with a tooltip would keep the touch from the canvas.
    override fun dispatchTouchEvent(event: MotionEvent) = false
}

private fun ExactCanvasView.invoker(hit: CanvasHitResult): SceneNode? {
    var node = scene.nodes[hit.topId] ?: scene.nodes[hit.pressableId]
    while (node != null) {
        if (node.hintId != 0) return node.takeUnless { it.isDisabled || it.inert }
        node = scene.nodes[node.parentId]
    }
    return null
}

/** What the canvas shows of an element, in pixels. */
private fun ExactCanvasView.hintPlace(node: SceneNode): Rect? {
    val at = FieldPlacement(turns = true)
    if (!isCanvasTargetLive(scene, node.id, node.generation, renderRootOverride) ||
        !at.resolve(scene, node, renderRootOverride, density, gestures::transformFor) ||
        at.left >= at.right || at.top >= at.bottom
    ) return null
    val seen = at.around(at.left, at.top, at.right, at.bottom)
    val place = Rect(
        (seen.left * density).roundToInt(), (seen.top * density).roundToInt(),
        (seen.right * density).roundToInt(), (seen.bottom * density).roundToInt(),
    )
    return place.takeIf { it.intersect(0, 0, width, height) }
}

/** A new anchor for each element, because Android can still wait to hide the tooltip of the last one. */
private fun ExactCanvasView.anchorHint(node: SceneNode): HintAnchor? {
    val words = scene.hint(node) ?: return null
    val place = hintPlace(node) ?: return null
    val anchor = HintAnchor(context, node, place, words)
    hintAnchor = anchor
    addView(anchor)
    anchor.layout(place.left, place.top, place.right, place.bottom)
    return anchor
}

/** Put the anchor under the mouse. Android then shows and hides the tooltip after its own delays. */
internal fun ExactCanvasView.hoverHint(event: MotionEvent) {
    val node = if (event.actionMasked == MotionEvent.ACTION_HOVER_EXIT) null
        else invoker(hitTest(event.x / density, event.y / density))
    if (pendingHint == null && hintAnchor?.let { it.node === node && it.isMounted } == true) return
    endHint()
    if (node != null) anchorHint(node)
}

internal fun ExactCanvasView.holdHint(hit: CanvasHitResult, event: MotionEvent) {
    val node = invoker(hit) ?: return
    if (event.buttonState and MotionEvent.BUTTON_PRIMARY.inv() != 0 || hit.contextId != 0 ||
        TEXT_SELECTION && hit.selectsText(scene) ||
        hit.gestures.any { id -> scene.nodes[id]?.let { it.isReorderHandle || "long-press" in it.gestureSpec } == true }
    ) return
    val token = node.inputIdentity()
    val x = event.x
    val y = event.y
    val source = event.source
    val time = event.downTime
    val hold = Runnable {
        pendingHint = null
        if (!isShown || !isAnnouncementSurfaceActive() || node.inputToken !== token ||
            invoker(hitTest(x / density, y / density)) !== node || scene.hint(node) == null) return@Runnable
        cancelActivePress()
        val anchor = anchorHint(node) ?: return@Runnable
        // Only a completed hold needs a touch on the anchor. Android uses its source to place the tooltip.
        val down = MotionEvent.obtain(time, time, MotionEvent.ACTION_DOWN, x - anchor.left, y - anchor.top, 0)
        try {
            down.source = source
            anchor.onTouchEvent(down)
            anchor.performLongClick(down.x, down.y)
            anchor.cancelLongPress()
        } finally {
            down.recycle()
        }
    }
    pendingHint = hold
    postDelayed(hold, ViewConfiguration.getLongPressTimeout().toLong())
}

/** The finger is up. Android leaves the tooltip for a moment. */
internal fun ExactCanvasView.liftHint(event: MotionEvent) {
    if (pendingHint != null) return endHint()
    val anchor = hintAnchor ?: return
    val up = MotionEvent.obtain(event)
    try {
        up.offsetLocation(-anchor.left.toFloat(), -anchor.top.toFloat())
        anchor.onTouchEvent(up)
    } finally {
        up.recycle()
    }
    // Android posts its hide callback on lift. Remove the anchor after the same 1.5 s delay.
    val remove = Runnable { endHint() }
    pendingHint = remove
    postDelayed(remove, 1500L)
}

/** End an open hint whose element has other words, has left or has moved. */
internal fun ExactCanvasView.followHint() {
    val anchor = hintAnchor ?: return
    val place = if (anchor.isMounted && !anchor.node.isDisabled) hintPlace(anchor.node) else null
    // A press or hover style can scale the element around its middle.
    if (place == null || scene.hint(anchor.node) != anchor.tooltipText || ExactCanvasView.exceededTouchSlop(
            place.exactCenterX() - anchor.place.exactCenterX(), place.exactCenterY() - anchor.place.exactCenterY(),
            touchSlop.toFloat(),
        )
    ) endHint()
}

internal fun ExactCanvasView.endHint() {
    pendingHint?.let(::removeCallbacks)
    pendingHint = null
    hintAnchor?.let(::removeView)
    hintAnchor = null
}
