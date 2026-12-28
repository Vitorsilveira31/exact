package exact.android

import android.content.Context
import android.view.ViewGroup
import android.view.accessibility.AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS
import exact.android.NativeViewHostTest.addNode

/** TalkBack returns to its place in a page that another one covered. The first page of an app is visit 0. */
internal fun testFocusReturnsToTheUncoveredPage() = listOf(0L, 7L).forEach { visit ->
    val ctx = Context().apply { resources.displayMetrics.density = 1f }
    ctx.getAccessibilityManagerForTest().setEnabledForTest(true)
    val view = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }
    ViewGroup(ctx).addView(view)
    val scene = SceneState().apply { roots = intArrayOf(1) }
    fun text(id: Int, parent: Int, y: Float) {
        addNode(scene, id, parent, KIND_TEXT, y = y, w = 200f, h = 40f).text = "Text $id"
    }
    addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 5))
    val list = addNode(scene, 2, 1, w = 200f, h = 200f, children = intArrayOf(3, 4))
    text(3, 2, 0f)
    text(4, 2, 50f)
    addNode(scene, 5, 1, w = 200f, h = 200f, children = intArrayOf(6))
    text(6, 5, 0f)
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, _, _ -> }, { _, _ -> })
    fun show(vararg pages: Pair<Long, Int>) {
        scene.entries.clear()
        scene.entryByNode.clear()
        for ((order, page) in pages.withIndex()) {
            val entry = SceneEntry(
                visit = page.first, nodeId = page.second, outlet = 1, colX = 0f, colW = 0f, order = order,
                modalGroup = 0, column = 0, presentation = 0, selected = true, backGuarded = false, isPlaceholder = false,
            )
            scene.entries.add(entry)
            scene.entryByNode[page.second] = entry
        }
        list.flags = if (pages.size > 1) FLAG_COVERED else 0
        scene.nodes[1]!!.children = pages.map { it.second }.toIntArray()
        ax.markGeometryStale()
        ax.onSceneUpdated()
    }
    fun focused() = (ax.focusedTarget() ushr 32).toInt()

    show(visit to 2)
    check(ax.performAction(4, ACTION_ACCESSIBILITY_FOCUS, null)) { "TalkBack goes to the second text" }
    show(visit to 2, 9L to 5)
    check(ax.performAction(6, ACTION_ACCESSIBILITY_FOCUS, null)) { "TalkBack goes to the new page" }
    show(visit to 2)
    check(focused() == 4) { "visit $visit: after Back, TalkBack is on ${focused()}" }
}
