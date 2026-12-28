package android.view

import android.view.inspector.WindowInspector

/** Runs what the views post. A frame runs the animation callbacks and commits what was invalidated. */
object Frames {
    val posts = ArrayDeque<() -> Unit>()
    var animations = mutableListOf<() -> Unit>()

    fun run(draws: Boolean = true) {
        val due = animations
        animations = mutableListOf()
        due.forEach { it() }
        if (draws) for (view in WindowInspector.roots) view.draw()
        while (posts.isNotEmpty()) posts.removeFirst()()
    }
}

class ViewTreeObserver {
    val commits = mutableListOf<Runnable>()

    fun registerFrameCommitCallback(callback: Runnable) {
        commits += callback
    }
}

class View(var layoutParams: Any? = null, val windowToken: Any? = null) {
    val viewTreeObserver = ViewTreeObserver()
    val isAttachedToWindow get() = this in WindowInspector.roots
    private var dirty = false

    /** Whether the frame that this window drew last could be captured. */
    val secure get() = (layoutParams as WindowManager.LayoutParams).flags and WindowManager.LayoutParams.FLAG_SECURE != 0

    fun postOnAnimation(action: Runnable) {
        Frames.animations += action::run
    }

    fun post(action: Runnable) {
        Frames.posts += action::run
    }

    fun invalidate() {
        dirty = true
    }

    fun draw() {
        if (!dirty) return
        dirty = false
        val commits = viewTreeObserver.commits.toList()
        viewTreeObserver.commits.clear()
        commits.forEach(Runnable::run)
    }
}

class WindowManager {
    val updated = mutableListOf<View>()

    fun updateViewLayout(view: View, params: LayoutParams) {
        check(view.layoutParams === params)
        require(view.isAttachedToWindow) { "not attached to window manager" }
        updated += view
    }

    class LayoutParams(@JvmField var token: Any? = null, @JvmField var flags: Int = 0) {
        @JvmField var screenBrightness = BRIGHTNESS_OVERRIDE_NONE

        companion object {
            const val BRIGHTNESS_OVERRIDE_NONE = -1f
            const val FLAG_SECURE = 0x2000
        }
    }
}

/** The decor view joins the window manager with the first resume, and shares its attributes. */
class Window {
    /** Each brightness that was written. */
    val levels = mutableListOf<Float>()
    private val params = WindowManager.LayoutParams()
    var attributes
        get() = params
        set(value) {
            check(value === params)
            levels += value.screenBrightness
        }
    val decorView = View(attributes, windowToken = Any())

    fun setFlags(flags: Int, mask: Int) {
        attributes.flags = attributes.flags and mask.inv() or (flags and mask)
    }
}
