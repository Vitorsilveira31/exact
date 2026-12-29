package exact.android

import android.graphics.Rect
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityNodeInfo
import android.view.inspector.WindowInspector
import java.io.PrintWriter

/** Writes what every window of the app shows, one element a line, also while the page keeps changing. */
internal fun dumpScreen(writer: PrintWriter, windows: List<View> = WindowInspector.getGlobalWindowViews()) {
    for (window in windows) writer.dumpView(window)
}

private fun PrintWriter.dumpView(view: View) {
    if (!view.isShown) return
    if (view is ExactCanvasView) {
        for (id in view.ax.exposedVirtualIds()) view.ax.createAccessibilityNodeInfo(id)?.let { dumpElement(it) }
    } else {
        view.createAccessibilityNodeInfo()?.let { dumpElement(it) }
    }
    if (view is ViewGroup) for (i in 0 until view.childCount) dumpView(view.getChildAt(i))
}

private fun PrintWriter.dumpElement(info: AccessibilityNodeInfo) {
    val testId = info.viewIdResourceName?.substringAfter(":id/").orEmpty()
    val text = if (info.isPassword) "" else (info.text ?: info.contentDescription ?: "").toString().replace('\n', ' ')
    if (!info.isVisibleToUser || testId.isEmpty() && text.isEmpty()) return
    val box = Rect().also(info::getBoundsInScreen)
    println("  element [${box.left},${box.top}][${box.right},${box.bottom}] testId=\"$testId\" text=\"$text\"")
}
