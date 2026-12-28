package android.view

open class View(val context: Any) {
    var focused = true
    fun hasWindowFocus() = focused
    var isDirty = false
    val isLaidOut = true
    val isShown = true
    val alpha = 1f
}

class ViewGroup(val child: View) : View(child.context) {
    val childCount = 1
    fun getChildAt(i: Int) = child
}
