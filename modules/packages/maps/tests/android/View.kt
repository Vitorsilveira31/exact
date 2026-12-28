package android.view

import android.content.Context
import android.graphics.Insets
import android.graphics.drawable.Drawable
import android.os.SystemClock

class MotionEvent(var action: Int, val x: Float, val y: Float) {
    val actionMasked get() = action

    companion object {
        const val ACTION_DOWN = 0
        const val ACTION_UP = 1
        const val ACTION_CANCEL = 3
    }
}

object Gravity {
    const val LEFT = 3
    const val CENTER = 17
    const val TOP = 48
}

class DisplayCutout(val safeInsetLeft: Int, val safeInsetTop: Int, val safeInsetRight: Int, val safeInsetBottom: Int)

class WindowInsets(private val bars: Insets, private val cutout: Insets) {
    object Type {
        fun systemBars() = 1
        fun displayCutout() = 2
    }

    val stableInsets get() = bars.also { check(android.os.Build.VERSION.SDK_INT < 30) }
    val displayCutout get() = DisplayCutout(cutout.left, cutout.top, cutout.right, cutout.bottom)
    fun getInsets(types: Int): Insets {
        check(types == 3 && android.os.Build.VERSION.SDK_INT >= 30)
        return Insets.max(bars, cutout)
    }
}

class ViewTreeObserver {
    interface OnPreDrawListener { fun onPreDraw(): Boolean }

    val listeners = mutableListOf<OnPreDrawListener>()
    fun addOnPreDrawListener(listener: OnPreDrawListener) { listeners.add(listener) }
    fun removeOnPreDrawListener(listener: OnPreDrawListener) { listeners.remove(listener) }
}

interface ViewParent { fun requestDisallowInterceptTouchEvent(disallow: Boolean) }

/** The window of the test. */
object Window {
    val observer = ViewTreeObserver()
    lateinit var root: View
    var insets: WindowInsets? = null
    val frames = mutableListOf<Runnable>()
    /** Tasks that other threads leave for the main thread. */
    val posted = ArrayDeque<Runnable>()
    val later = mutableListOf<Runnable>()
    var held = false
    val parent = object : ViewParent {
        override fun requestDisallowInterceptTouchEvent(disallow: Boolean) { held = disallow }
    }

    /** One drawn frame. */
    fun draw() {
        frames.toList().also { frames.clear() }.forEach { it.run() }
        observer.listeners.toList().forEach { check(it.onPreDraw()) }
    }
}

open class View(val context: Context) {
    companion object {
        const val VISIBLE = 0
        const val INVISIBLE = 4
    }

    object MeasureSpec {
        const val EXACTLY = 1 shl 30
        fun makeMeasureSpec(size: Int, mode: Int) = size or mode
    }

    val resources get() = context.resources
    var width = 0
    var height = 0
    var x = 0
    var y = 0
    var measuredWidth = 0
    var measuredHeight = 0
    var minimumHeight = 0
    var visibility = VISIBLE
    var translationX = 0f
    var translationY = 0f
    var isFocusable = false
    var background: Drawable? = null
    var contentDescription: CharSequence? = null
    var layoutParams: ViewGroup.LayoutParams? = null
    open val parent: ViewParent? = Window.parent
    var group: ViewGroup? = null
    val viewTreeObserver = Window.observer
    val rootView get() = Window.root
    val rootWindowInsets get() = Window.insets
    private var press: ((View) -> Unit)? = null
    protected var sides = 0

    fun setOnClickListener(listener: (View) -> Unit) { press = listener }
    fun performClick(): Boolean { press?.invoke(this); return press != null }
    fun setPadding(left: Int, top: Int, right: Int, bottom: Int) { sides = left + right }
    fun post(task: Runnable) = true.also { synchronized(Window.posted) { Window.posted.add(task) } }
    fun postOnAnimation(task: Runnable) { Window.frames.add(task) }
    fun postDelayed(task: Runnable, delay: Long) = Window.later.add(task)
    fun getLocationInWindow(at: IntArray) { at[0] = x; at[1] = y }
    fun measure(width: Int, height: Int) {
        val exact = MeasureSpec.EXACTLY
        measuredWidth = if (width >= exact) width - exact else wide()
        measuredHeight = if (height >= exact) height - exact else maxOf(minimumHeight, 20)
    }
    protected open fun wide() = 0

    open fun onTouchEvent(event: MotionEvent) = false
    open fun dispatchTouchEvent(event: MotionEvent) = onTouchEvent(event)
    open fun getAccessibilityClassName(): CharSequence = "android.view.View"
    protected open fun onAttachedToWindow() = Unit
    protected open fun onDetachedFromWindow() = Unit
    open fun onVisibilityAggregated(visible: Boolean) = Unit

    fun bringToFront() { group!!.children.run { remove(this@View); add(this@View) } }
    fun attach() = onAttachedToWindow()
    fun detach() = onDetachedFromWindow()
}

open class ViewGroup(context: Context) : View(context) {
    open class LayoutParams(val width: Int, val height: Int) {
        companion object {
            const val MATCH_PARENT = -1
            const val WRAP_CONTENT = -2
        }
    }

    val children = mutableListOf<View>()
    fun getChildAt(at: Int) = children[at]
    fun addView(view: View) { view.group = this; children.add(view) }
    fun addView(view: View, at: Int, params: LayoutParams) { view.layoutParams = params; children.add(at, view) }
    fun removeView(view: View) { children.remove(view) }
    fun removeAllViews() = children.clear()
    override fun dispatchTouchEvent(event: MotionEvent) =
        children.asReversed().any { it.dispatchTouchEvent(event) } || onTouchEvent(event)
}

/** Like Android's, it takes a listener of this class for double taps too, and then the second tap is no single one. */
class GestureDetector(context: Context, private val listener: SimpleOnGestureListener) {
    interface OnDoubleTapListener
    open class SimpleOnGestureListener : OnDoubleTapListener { open fun onSingleTapUp(event: MotionEvent) = false }

    private var down: Pair<Float, Float>? = null
    private var doubles: OnDoubleTapListener? = listener
    private var lastUp = -1000L
    private var second = false
    fun setOnDoubleTapListener(listener: OnDoubleTapListener?) { doubles = listener }
    fun setIsLongpressEnabled(enabled: Boolean) = check(!enabled)
    fun onTouchEvent(event: MotionEvent): Boolean {
        val from = down
        val now = SystemClock.uptimeMillis()
        if (event.actionMasked == MotionEvent.ACTION_DOWN) {
            down = event.x to event.y
            second = doubles != null && now - lastUp < 300
            return false
        }
        down = null
        lastUp = now
        if (from == null || second) return false
        return kotlin.math.abs(event.x - from.first) + kotlin.math.abs(event.y - from.second) < 16 && listener.onSingleTapUp(event)
    }
}
