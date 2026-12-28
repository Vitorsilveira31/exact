package exact.android

import android.content.Context
import android.view.MotionEvent
import java.nio.ByteBuffer

internal const val POINTER_EVENTS = true

// NativeEvent tags from scene/tables/scene.json.
private const val POINTER_DOWN = 25
private const val POINTER_MOVE = 26
private const val POINTER_UP = 27
private const val POINTER_CANCEL = 69

open class PointerNode : ControlNode() {
    /** Whether the node has any pointer action, and whether it has one for the moves. */
    internal var hearsPointer = false
    internal var hearsMoves = false
}

internal val SceneNode.takesPointer get() = hearsPointer && !isDisabled

internal fun SceneNode.clearPointer() {
    hearsPointer = false
    hearsMoves = false
}

internal fun SceneNode.readPointer(buf: ByteBuffer) {
    val tag = buf.get(buf.position()).toInt()
    if (tag != 0x2a && tag != 0x2b) return clearPointer()
    buf.get()
    hearsPointer = true
    hearsMoves = tag == 0x2b
}

internal open class PointerHit : CanvasHitState() {
    /** The innermost element under the touch that hears the pointer. */
    var pointerId = 0
}

internal fun CanvasHitResult.meetPointer(node: SceneNode) {
    if (pointerId == 0 && node.takesPointer) pointerId = node.id
}

abstract class PointerCanvas(context: Context) : ControlCanvas(context) {
    internal val pointers = PointerHold(this)
}

/** Tells an element about the finger, pen or mouse button that went down on it, up to its one end. */
internal class PointerHold(private val view: PointerCanvas) {
    /** A whole scene uses its nodes again for other elements, so a press keeps none of them. */
    private class Press(val id: Int, val generation: Int, val document: Int, val pointer: Int, val type: Int) {
        var place = ""
        var keys = 0
    }

    private val canvas get() = view as ExactCanvasView
    private val scene get() = canvas.scene
    private var press: Press? = null

    fun began(id: Int, event: MotionEvent) {
        val node = scene.nodes[id] ?: return
        if (event.buttonState and MotionEvent.BUTTON_PRIMARY.inv() != 0) return
        val held = Press(id, node.generation, scene.generation, event.getPointerId(0), event.pointerType(0))
        held.locate(event, 0)
        press = held
        send(held, POINTER_DOWN, event.contactPressure(0))
    }

    /** Offer each later event of the touch, before the canvas scrolls with it or presses a button. */
    fun follow(event: MotionEvent) {
        val held = press ?: return
        val action = event.actionMasked
        val index = event.findPointerIndex(held.pointer)
        val lifts = action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP && event.actionIndex == index
        // The system takes back a finger that turns out to be a palm.
        val taken = action == MotionEvent.ACTION_CANCEL || lifts && event.flags and MotionEvent.FLAG_CANCELED != 0
        if (taken || index < 0 || action == MotionEvent.ACTION_DOWN) return takeAway()
        if (!lifts && action != MotionEvent.ACTION_MOVE) return
        val moved = held.locate(event, index)
        if (lifts) {
            press = null
            send(held, POINTER_UP)
        } else if (moved && scene.nodes[held.id]?.hearsMoves == true) {
            send(held, POINTER_MOVE, event.contactPressure(index))
        }
    }

    /** End the press of an element that the app disabled or covered. */
    fun recheck() {
        val held = press ?: return
        val live = isCanvasTargetLive(scene, held.id, held.generation, canvas.renderRootOverride)
        if (!live || scene.nodes[held.id]?.takesPointer != true) takeAway()
    }

    /** Something else has the touch now. No `press` follows. */
    fun takeAway() {
        val held = press ?: return
        press = null
        canvas.cancelActivePress()
        send(held, POINTER_CANCEL)
    }

    /** Whether the pointer is at another place than before. */
    private fun Press.locate(event: MotionEvent, index: Int): Boolean {
        keys = event.heldKeys
        val now = canvas.pointerPlace(id, event.getX(index), event.getY(index))
        return (now != place).also { place = now }
    }

    private fun send(held: Press, kind: Int, pressure: Float? = null) {
        if (scene.generation != held.document || scene.nodes[held.id]?.generation != held.generation) return
        val contact = if (pressure == null) "0,0" else "$pressure,1"
        canvas.commitGesture(held.id, kind, "${held.place},$contact,${held.type or held.keys}")
    }
}

/** 0.5 for a mouse and a screen without a sensor (https://www.w3.org/TR/pointerevents/#dom-pointerevent-pressure). */
private fun MotionEvent.contactPressure(index: Int): Float {
    val measured = getToolType(index) != MotionEvent.TOOL_TYPE_MOUSE &&
        device?.getMotionRange(MotionEvent.AXIS_PRESSURE, source) != null
    return if (measured) getPressure(index).coerceIn(0f, 1f) else 0.5f
}
