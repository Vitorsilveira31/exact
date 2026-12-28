package exact.android

import android.content.Context
import android.view.accessibility.AccessibilityNodeInfo
import exact.android.NativeViewHostTest.addNode

private fun expectEqual(expected: Any?, actual: Any?, what: String) =
    check(expected == actual) { "$what: expected $expected, got $actual" }

internal fun testSvgAccessibleName() {
    val view = ExactCanvasView(Context()).apply { setSizeForTest(100, 100) }
    val scene = SceneState().apply { roots = intArrayOf(1) }
    val svg = addNode(scene, 1, kind = KIND_SVG)
    val ax = CanvasAccessibility(view, scene, GestureController(), { _, _, _ -> }, { _, _ -> })
    fun readImage(): AccessibilityNodeInfo? {
        scene.revision++
        return ax.createAccessibilityNodeInfo(svg.id)
    }
    svg.role = ROLE_IMAGE
    for (name in listOf("Food", "Lunch")) {
        svg.label = name
        val info = requireNotNull(readImage()) { "Named SVG missing" }
        expectEqual("android.widget.ImageView", info.className, "SVG class")
        expectEqual(name, info.contentDescription, "SVG name")
    }
    svg.flags = FLAG_AX_HIDDEN
    expectEqual(null, readImage(), "Hidden SVG")
    svg.flags = 0
    svg.label = ""
    svg.role = ROLE_NONE
    expectEqual(null, readImage(), "Decorative SVG")
}
