package exact.android.power

import android.app.Activity
import android.content.Context
import android.content.ContextWrapper
import android.view.View
import android.view.WindowManager.LayoutParams
import android.view.inspector.WindowInspector
import exact.android.Native

internal const val WINDOW_REQUESTS = true

/** An element with `screencapture="none"` is displayed. The other bit says that one is mounted. */
private const val SHOWN = 1

internal object WindowNative {
    @JvmStatic external fun capture(handle: Long): Int

    /** From 0 to 1, or `BRIGHTNESS_OVERRIDE_NONE`. */
    @JvmStatic external fun brightness(handle: Long): Float
}

/** What the displayed elements ask of this activity's windows (LLP 1172.008.001 D4, D5). */
open class WindowRequestActivity : Activity() {
    // The engine owner writes it: what the last action it posted, or the scene in flight, asks.
    private var asked = 0
    private var askedLevel = LayoutParams.BRIGHTNESS_OVERRIDE_NONE

    // The rest belongs to the UI thread.
    private var capture = 0
    private var waiting = false
    private lateinit var moving: () -> Boolean

    /** What the window had before the first request, while one holds. */
    private var ownLevel: Float? = null

    /** The windows whose flag this class set. A flag that something else set stays. */
    private val secured = mutableSetOf<View>()

    /** [moving] says whether a page that left the scene is still drawn. */
    internal fun bindWindowRequests(moving: () -> Boolean) {
        this.moving = moving
    }

    /**
     * Take [next], the request after a scene read. A new request goes to [post] at once, ahead of the
     * scene that shows the element. One that ended waits for the scene that left the element out: the
     * caller gives the result to [applyCapture] when it has applied that scene. [ahead] says that a
     * scene is still on its way to the window.
     */
    internal fun takeCapture(next: Int, delta: Boolean, ahead: Boolean, post: (Runnable) -> Unit): Int {
        val now = if (delta || ahead) next or asked else next
        if (now != asked) post(Runnable { applyCapture(now) })
        asked = if (delta) next else now
        return next
    }

    /** The window's brightness. The system's own setting stays, and applies again without a request. */
    internal fun takeBrightness(next: Float, post: (Runnable) -> Unit) {
        if (next == askedLevel) return
        askedLevel = next
        post(Runnable {
            val params = window.attributes
            val own = ownLevel ?: params.screenBrightness
            ownLevel = own.takeIf { next >= 0f }
            params.screenBrightness = if (next >= 0f) next else own
            window.attributes = params
        })
    }

    internal fun applyCapture(next: Int) {
        if (next == capture) return
        capture = next
        settle()
    }

    /** A back gesture is about to show the page under this one. */
    internal fun revealCapture() {
        if (capture == 0) return
        secure()
        settle()
    }

    /** A dialog, a menu or a hint has opened, and has not drawn yet. */
    internal fun secureNewWindow() {
        if (capture and SHOWN != 0 || waiting) secure()
    }

    private fun settle() {
        if (capture and SHOWN != 0) {
            secure()
        } else if (secured.isNotEmpty() && !waiting) {
            waiting = true
            window.decorView.postOnAnimation(::release)
        }
    }

    /** Clear each window once it has drawn a frame without the element. */
    private fun release() {
        waiting = false
        if (capture and SHOWN != 0) return
        if (moving()) return settle()
        secured.retainAll(windows())
        for (root in secured) {
            root.viewTreeObserver.registerFrameCommitCallback {
                root.post {
                    // A dialog or a menu can close after its last frame.
                    if (capture and SHOWN == 0 && !waiting && secured.remove(root) && root.isAttachedToWindow) {
                        flag(root, false)
                    }
                }
            }
            root.invalidate()
        }
    }

    private fun secure() {
        val open = windows()
        secured.retainAll(open)
        for (root in open) if (flag(root, true)) secured += root
    }

    /** The activity's window, its dialogs, and the menus over them. A parent comes before its menus. */
    private fun windows(): Set<View> {
        val decor = window.decorView
        val open = linkedSetOf(decor)
        val tokens = listOfNotNull(window.attributes.token, decor.windowToken).toMutableSet()
        for (root in WindowInspector.getGlobalWindowViews()) {
            val params = root.layoutParams as? LayoutParams ?: continue
            if (params.token !in tokens) continue
            open += root
            root.windowToken?.let(tokens::add)
        }
        return open
    }

    /** Whether the flag of [root] changed. */
    private fun flag(root: View, on: Boolean): Boolean {
        val own = root === window.decorView
        val params = if (own) window.attributes else root.layoutParams as LayoutParams
        if ((params.flags and LayoutParams.FLAG_SECURE != 0) == on) return false
        val flags = if (on) LayoutParams.FLAG_SECURE else 0
        if (own) {
            window.setFlags(flags, LayoutParams.FLAG_SECURE)
        } else {
            params.flags = params.flags and LayoutParams.FLAG_SECURE.inv() or flags
            windowManager.updateViewLayout(root, params)
        }
        return true
    }
}

/** On the engine owner, after each scene read. */
internal fun WindowRequestActivity.takeWindowRequests(handle: Long, delta: Boolean, post: (Runnable) -> Unit): Int {
    takeBrightness(WindowNative.brightness(handle), post)
    return takeCapture(WindowNative.capture(handle), delta, Native.inFlightSeq(handle) != 0L, post)
}

/** Call it after a dialog, a menu or a hint with this context has opened. */
internal fun Context.secureNewWindow() {
    val contexts = generateSequence(this) { (it as? ContextWrapper)?.baseContext }
    contexts.firstNotNullOfOrNull { it as? WindowRequestActivity }?.secureNewWindow()
}
