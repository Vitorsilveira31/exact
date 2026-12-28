package exact.android

import android.content.Context
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeProvider

internal const val NODE_VIEWS = true

/** Gives [CanvasAccessibility] its [NodeViews]. */
internal abstract class NodeViewProvider : AccessibilityNodeProvider() {
    val nodeViews = NodeViews(this as CanvasAccessibility)
}

internal val ExactCanvasView.nodeViews get() = ax.nodeViews

/**
 * The views beside a canvas that stand for nodes of its page: fields and web frames.
 *
 * A screen reader goes through the views of a layout one after the other, so it would read them after
 * the whole page. The canvas lists each of them among its own nodes instead, where the page has it.
 */
internal class NodeViews(private val ax: CanvasAccessibility) {
    private val views = HashMap<Int, View>()

    /** The canvas node that lists the view of each node that shows. */
    private val parents = HashMap<Int, Int>()

    operator fun contains(id: Int) = id in views

    /** The view that the canvas lists for this node. Behind a sheet the canvas lists nothing. */
    operator fun get(id: Int): View? =
        if (id in parents && ax.isSurfaceExposed()) views[id]?.takeIf { it.visibility == View.VISIBLE } else null

    operator fun set(id: Int, view: View) {
        views[id] = view
        ax.stale = true
    }

    /** Forgets the view, unless another one has taken its node. */
    fun remove(id: Int, view: View) {
        if (views.remove(id, view)) ax.stale = true
    }

    fun clear() = parents.clear()

    fun place(id: Int, parent: Int) {
        parents[id] = parent
    }

    /** The nodes that a screen reader finds in the canvas, with those of the views. */
    fun with(exposed: Set<Int>): Set<Int> = exposed + parents.keys.filter { this[it] != null }

    /** Tells the view's own node which one lists it. */
    fun join(id: Int, view: View, info: AccessibilityNodeInfo) {
        ax.refresh()
        if (this[id] === view) info.setParent(ax.view, parents.getValue(id))
    }

    fun leaveOut(children: ArrayList<View>) {
        ax.refresh()
        children.removeAll { view -> parents.keys.any { this[it] === view } }
    }
}

/** The layout around a canvas. It does not list the views that the canvas lists. */
internal abstract class NodeViewLayout(context: Context) : StopLayout(context) {
    override fun addChildrenForAccessibility(outChildren: ArrayList<View>) {
        super.addChildrenForAccessibility(outChildren)
        val canvas = (0 until childCount).firstNotNullOfOrNull { getChildAt(it) as? ExactCanvasView }
        canvas?.nodeViews?.leaveOut(outChildren)
    }
}
