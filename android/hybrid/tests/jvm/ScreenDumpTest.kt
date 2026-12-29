package exact.android

import android.graphics.Rect
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.FrameLayout
import java.io.PrintWriter
import java.io.StringWriter

/** A page with a password field, and a popover in a window of its own. The canvases have two pixels to the dp. */
fun testScreenDump(create: (SceneState) -> ExactCanvasView) {
    val page = SceneState()
    page.publish(1, true, listOf(
        ToggleBox(1, 0, listOf(0f, 0f, 200f, 200f), children = listOf(2, 4)),
        ToggleBox(2, 1, listOf(10f, 20f, 100f, 30f), KIND_BUTTON, FLAG_PRESSABLE, listOf(3)),
        ToggleBox(3, 2, listOf(0f, 0f, 100f, 30f), KIND_TEXT),
        ToggleBox(4, 1, listOf(0f, 60f, 50f, 20f), KIND_TEXT),
    ))
    page.nodes.getValue(2).testId = "save"
    page.nodes.getValue(3).text = "Save"
    page.nodes.getValue(4).text = "one\ntwo"
    val menu = SceneState()
    menu.publish(1, true, listOf(ToggleBox(1, 0, listOf(0f, 0f, 100f, 30f), KIND_TEXT)))
    menu.nodes.getValue(1).apply { testId = "rename"; text = "Rename" }

    val canvas = create(page)
    val window = FrameLayout(canvas.context)
    window.addView(canvas)
    window.addView(object : View(canvas.context) {
        override fun createAccessibilityNodeInfo() = AccessibilityNodeInfo.obtain(this).apply {
            isVisibleToUser = true
            isPassword = true
            viewIdResourceName = "org.example:id/secret"
            text = "hunter2"
            setBoundsInScreen(Rect(0, 200, 400, 260))
        }
    })
    val out = StringWriter()
    dumpScreen(PrintWriter(out), listOf(window, create(menu)))
    requireHybridEquals(
        """
        |  element [20,40][220,100] testId="save" text="Save"
        |  element [20,40][220,100] testId="" text="Save"
        |  element [0,120][100,160] testId="" text="one two"
        |  element [0,200][400,260] testId="secret" text=""
        |  element [0,0][200,60] testId="rename" text="Rename"
        |""".trimMargin(),
        out.toString(),
        "the dump",
    )
}
