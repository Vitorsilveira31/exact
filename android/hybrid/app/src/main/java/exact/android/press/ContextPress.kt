package exact.android

import android.os.SystemClock
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.ViewConfiguration
import java.nio.ByteBuffer

internal const val CONTEXT_MENUS = true

private const val CONTEXTMENU = 18

open class ContextNode : PointerNode() {
    /** Whether the node has a `contextmenu` action. */
    internal var actsOnContext = false

    /** The menu that `contextPopover` names, or 0. */
    internal var contextMenu = 0
}

open class ContextOwner : SelectionOwner() {
    internal var contextHold: ContextHold? = null
}

internal val SceneNode.asksContext get() = (actsOnContext || contextMenu != 0) && !isDisabled

internal fun SceneNode.clearContext() {
    actsOnContext = false
    contextMenu = 0
}

internal fun SceneNode.readContext(buf: ByteBuffer) {
    val tag = buf.get(buf.position()).toInt()
    if (tag != 0x24 && tag != 0x25) return clearContext()
    buf.get()
    actsOnContext = tag == 0x25
    contextMenu = buf.int
}

/** What a screen reader says the long press does, or null for its own words. */
internal fun SceneState.contextName(node: SceneNode) = nodes[node.contextMenu]?.label?.ifEmpty { null }

/** A press on an element with an action or a menu, until it is long enough. */
internal class ContextHold(
    val canvas: ExactCanvasView, private val target: SceneNode, private val down: MotionEvent,
) : Runnable {
    private val scene = canvas.scene
    private val generation = target.generation
    private val token = target.inputIdentity()

    /** Whether the press has been answered. The rest of the touch does nothing. */
    var done = false
        private set

    override fun run() {
        if (!canvas.isShown || !canvas.isAnnouncementSurfaceActive() || target.inputToken !== token || !target.asksContext ||
            !isCanvasTargetLive(scene, target.id, generation, canvas.renderRootOverride)
        ) return
        // The canvas gives up what still waits when it yields.
        done = true
        canvas.yieldTouch(down)
        canvas.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS)
        answer(buttons = 0)
    }

    /** The second button of a mouse or a pen does not wait. */
    fun click() {
        done = true
        answer(buttons = 2)
    }

    private fun answer(buttons: Int) {
        canvas.sendContext(target, down, buttons)
        down.recycle()
    }

    fun stop() {
        if (done) return
        canvas.removeCallbacks(this)
        down.recycle()
    }
}

/** Begin to wait for a long press. True if a second button was pressed, which asks at once. */
internal fun SceneState.holdContext(canvas: ExactCanvasView, hit: CanvasHitResult, event: MotionEvent): Boolean {
    endContext()
    val node = nodes[hit.contextId] ?: return false
    val second = event.isButtonPressed(MotionEvent.BUTTON_SECONDARY) || event.isButtonPressed(MotionEvent.BUTTON_STYLUS_PRIMARY)
    // Selectable text, a reorder handle and an element that hears a long press keep it.
    val taken = TEXT_SELECTION && hit.selectsText(this) ||
        hit.gestures.any { id -> nodes[id]?.let { it.isReorderHandle || "long-press" in it.gestureSpec } == true }
    if (taken && !second) return false
    val hold = ContextHold(canvas, node, MotionEvent.obtain(event))
    contextHold = hold
    if (second) hold.click() else canvas.postDelayed(hold, ViewConfiguration.getLongPressTimeout().toLong())
    return second
}

/** Offer the rest of a touch of [canvas] to the press. True once the press has been answered. */
internal fun SceneState.touchContext(canvas: ExactCanvasView, event: MotionEvent): Boolean {
    val hold = contextHold?.takeIf { it.canvas === canvas } ?: return false
    val action = event.actionMasked
    val lifts = action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL
    if (lifts || !hold.done && action != MotionEvent.ACTION_MOVE) endContext()
    return hold.done
}

/** Give up a press that still waits, as a drag does when it begins. */
internal fun SceneState.dropContext(canvas: ExactCanvasView) {
    if (contextHold?.let { it.canvas === canvas && !it.done } == true) endContext()
}

private fun SceneState.endContext() {
    contextHold?.stop()
    contextHold = null
}

/** What an accessibility service asks for: a long press on the middle of the element. */
internal fun ExactCanvasView.askContext(node: SceneNode): Boolean {
    val box = FieldPlacement(turns = true)
    if (!node.asksContext || !box.resolve(scene, node, renderRootOverride, density, gestures::transformFor)) return false
    val now = SystemClock.uptimeMillis()
    val (x, y) = box.shown(node.shownWidth / 2, node.shownHeight / 2)
    val event = MotionEvent.obtain(now, now, MotionEvent.ACTION_DOWN, x * density, y * density, 0)
    sendContext(node, event, buttons = 0)
    event.recycle()
    return true
}

/** The record of a `contextmenu` event. As in Chromium, a long press has no button. */
private fun ExactCanvasView.sendContext(target: SceneNode, event: MotionEvent, buttons: Int) {
    // The session runs the closest action, whose own box the first two numbers are for.
    val acts = generateSequence(target) { scene.nodes[it.parentId] }.firstOrNull { it.asksContext && it.actsOnContext } ?: target
    val place = pointerPlace(acts.id, event.x, event.y)
    commitGesture(target.id, CONTEXTMENU, "$place,0,$buttons,${event.pointerType(0) or event.heldKeys}")
}
