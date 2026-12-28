package exact.android

import android.content.Context
import exact.android.NativeViewHostTest.addNode

private fun expectEqual(expected: Any?, actual: Any?, what: String) =
    check(expected == actual) { "$what: expected $expected, got $actual" }

/** A grouped list's title and value: hidden texts in a group that has their words as its name. */
internal fun testNamedGroupIsOneStopWhileItsContentsAreSilent() {
    val ctx = Context().apply { resources.displayMetrics.density = 1f }
    ctx.getAccessibilityManagerForTest().setEnabledForTest(true)
    val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }
    val scene = SceneState()
    addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2))
    val pair = addNode(scene, 2, parentId = 1, w = 200f, h = 44f, children = intArrayOf(3))
    pair.role = ROLE_GROUP
    pair.label = "Meaning, Cat"
    addNode(scene, 3, parentId = 2, w = 100f, h = 44f, children = intArrayOf(4))
    val title = addNode(scene, 4, parentId = 3, kind = KIND_TEXT, w = 100f, h = 44f, flags = FLAG_AX_HIDDEN)
    title.text = "Meaning"
    scene.roots = intArrayOf(1)
    val ax = CanvasAccessibility(canvasView, scene, GestureController(), { _, _, _ -> }, { _, _ -> })
    expectEqual(setOf(2), ax.exposedVirtualIds(), "a named group with silent contents is one stop")
    expectEqual("Meaning, Cat", ax.createAccessibilityNodeInfo(2)?.contentDescription, "its name")
    expectEqual(2, ax.getVirtualViewAt(20f, 20f), "touch finds the group")

    title.flags = 0
    ax.markGeometryStale()
    expectEqual(setOf(4), ax.exposedVirtualIds(), "a group with a readable text leaves the stop to it")
    title.flags = FLAG_AX_HIDDEN
    pair.role = ROLE_NONE
    ax.markGeometryStale()
    expectEqual(emptySet<Int>(), ax.exposedVirtualIds(), "a box without a role is no stop")
}

/** A card with a press, a picture, two texts, a text with a link and a button of its own. */
internal fun testElementNamedByItsContentsIsOneStop() {
    val ctx = Context().apply { resources.displayMetrics.density = 1f }
    ctx.getAccessibilityManagerForTest().setEnabledForTest(true)
    val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }
    val scene = SceneState().apply { roots = intArrayOf(1) }
    fun text(id: Int, parent: Int, words: String, vararg children: Int, flags: Int = 0) {
        addNode(scene, id, parent, KIND_TEXT, w = 200f, h = 20f, flags = flags, children = children).text = words
    }
    addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 9))
    addNode(scene, 2, 1, w = 200f, h = 100f, flags = FLAG_PRESSABLE, children = intArrayOf(3, 4, 5, 7)).role = ROLE_BUTTON
    addNode(scene, 3, 2, KIND_IMAGE, w = 20f, h = 20f).apply { role = ROLE_IMAGE; label = "Red dot" }
    text(4, 2, "Team dinner")
    text(5, 2, "See the ", 6)
    text(6, 5, "menu", flags = FLAG_PRESSABLE)
    val join = addNode(scene, 7, 2, w = 200f, h = 20f, flags = FLAG_PRESSABLE, children = intArrayOf(8))
    join.role = ROLE_BUTTON
    text(8, 7, "Join")
    addNode(scene, 9, 1, y = 100f, w = 200f, h = 20f, children = intArrayOf(10)).role = ROLE_HEADING
    text(10, 9, "Folders")
    val ax = CanvasAccessibility(canvasView, scene, GestureController(), { _, _, _ -> }, { _, _ -> })
    ax.exposedVirtualIds()
    fun stop(id: Int) =
        ax.createAccessibilityNodeInfo(id)!!.let { listOf(it.text, it.contentDescription, it.isScreenReaderFocusable) }
    expectEqual(listOf(null, "Red dot Team dinner See the menu", true), stop(2), "a card")
    expectEqual(listOf(null, "Join", true), stop(7), "a button in it")
    expectEqual(listOf("Team dinner", null, false), stop(4), "a text in it")
    expectEqual(listOf(null, "Folders", true), stop(9), "a heading")
    join.flags = FLAG_PRESSABLE or FLAG_DISABLED
    expectEqual(listOf(null, "Join", true), stop(7), "a disabled button in it")
    scene.nodes[4]!!.flags = FLAG_AX_HIDDEN
    expectEqual(listOf(null, "Red dot See the menu", true), stop(2), "a card with a hidden text")
    scene.nodes[2]!!.label = "Dinner"
    expectEqual("Dinner", stop(2)[1], "a card with a name of its own")
}
