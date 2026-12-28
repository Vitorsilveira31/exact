package exact.android

import android.view.View
import android.view.ViewTreeObserver

internal const val FOCUS_PAIRS = true

internal fun focusPairs(page: View, scene: SceneState, canvas: ExactCanvasView?) = FocusPairs(page, scene, canvas)

/**
 * Names the other element of each focus event of the fields in [page], as its node and generation.
 *
 * Android tells the old view that it lost the focus, then the window's observers both views, and then the
 * new view that it has the focus. A loss waits for the observers, in the same call.
 */
internal class FocusPairs(
    private val page: View,
    private val scene: SceneState,
    private val canvas: ExactCanvasView?,
) : ViewTreeObserver.OnGlobalFocusChangeListener {
    private class Loss(val node: String, val send: (String) -> Unit)

    private var loss: Loss? = null
    private var from = ""

    init {
        page.viewTreeObserver.addOnGlobalFocusChangeListener(this)
    }

    /** Send a focus event of the field [id] once its other element is known. */
    fun pair(id: Int, gen: Int, focused: Boolean, send: (other: String) -> Unit) {
        val node = "$id $gen"
        settle(if (focused) node else "")
        if (focused) return send(from)
        val lost = Loss(node, send)
        loss = lost
        // A page outside a window has no observers.
        if (!page.isAttachedToWindow) settle("") else page.post { if (loss === lost) settle("") }
    }

    override fun onGlobalFocusChanged(old: View?, new: View?) {
        // The window can choose a view itself after a loss, and then names no old one.
        from = nodeOf(old, left = true).ifEmpty { loss?.node.orEmpty() }
        settle(nodeOf(new, left = false))
    }

    private fun settle(to: String) {
        val lost = loss ?: return
        loss = null
        lost.send(to)
    }

    /** The element that [view] shows, or the nearest one around it. [left] is whether the view just lost the focus. */
    private fun nodeOf(view: View?, left: Boolean): String {
        var at = view
        while (at != null) {
            val id = when {
                at is ExactFieldHost.ExactEditText -> at.binding?.id
                at === canvas -> canvas?.keysNode(left)
                else -> at.tag as? Int
            }
            scene.nodes[id]?.let { return "$id ${it.generation}" }
            at = at.parent as? View
        }
        return ""
    }
}
