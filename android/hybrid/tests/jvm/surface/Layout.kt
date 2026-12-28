package android.widget

import android.graphics.Canvas
import android.view.View

open class FrameLayout(context: android.content.Context = android.content.Context()) {
    open fun dispatchDraw(canvas: Canvas) {}
    open fun onDescendantInvalidated(child: View, target: View) {}
    open fun onLayout(changed: Boolean, l: Int, t: Int, r: Int, b: Int) {}
    fun addView(view: Any) = children.add(view)

    class LayoutParams(var width: Int, var height: Int)
    val children = ArrayList<Any>()
    val later = ArrayList<Runnable>()

    fun addView(view: Any, index: Int, params: LayoutParams) = children.add(index, view)

    fun removeView(view: Any) {
        check(children.remove(view))
    }

    fun removeCallbacks(run: Runnable) = later.removeAll { it === run }

    fun postDelayed(run: Runnable, afterMs: Long): Boolean {
        check(afterMs > 0)
        return later.add(run)
    }
}
