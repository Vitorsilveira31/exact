package exact.android

import android.app.Activity
import android.app.UiModeManager
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.Rect
import android.os.Build
import android.os.SystemClock
import android.view.PixelCopy
import android.view.View
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityManager
import android.widget.FrameLayout
import exact.android.images.ImageStore
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import kotlin.math.roundToInt

internal fun CanvasProbe.checkGlassPixels(activity: Activity) {
    val ready = CountDownLatch(1)
    val density = activity.resources.displayMetrics.density
    fun px(dp: Int) = (dp * density).roundToInt()
    val image = Bitmap.createBitmap(px(100), px(100), Bitmap.Config.ARGB_8888)
    var blur = false
    val scene = SceneState()
    lateinit var view: ExactCanvasView
    lateinit var fields: ExactFieldHost
    lateinit var content: FrameLayout
    val coverage = mutableListOf<Pair<Boolean, Boolean>>()
    onMain {
        content = object : FrameLayout(activity) {
            override fun requestSendAccessibilityEvent(child: View, event: AccessibilityEvent): Boolean {
                if (child === view && event.eventType == AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED) {
                    fun solid(id: Int) = scene.hasOpaqueBackground(scene.nodes.getValue(id), 255)
                    coverage.add(solid(2) to solid(9))
                }
                return super.requestSendAccessibilityEvent(child, event)
            }
        }
        scene.roots = intArrayOf(1, 4, 5, 2, 6, 7, 9)
        fun box(id: Int, x: Float, y: Float, width: Float, height: Float) = SceneNode(id).also {
            it.x = x
            it.y = y
            it.width = width
            it.height = height
            scene.nodes[id] = it
        }
        box(1, 0f, 0f, 80f, 160f).bgColor = Color.BLACK
        box(2, 20f, 40f, 120f, 100f).children = intArrayOf(3)
        box(3, 56f, 12f, 8f, 8f).apply {
            parentId = 2
            bgColor = Color.GREEN
        }
        box(4, 40f, 80f, 32f, 20f).flags = FLAG_PRESSABLE
        box(5, 88f, 102f, 40f, 32f).apply {
            kind = KIND_FIELD
            fieldHints = FieldHints(0, 0)
        }
        scene.editableIds.add(5)
        box(6, 0f, 0f, 100f, 16f).opacity = 0.8f
        box(7, 0f, 16f, 100f, 16f).apply {
            opacity = 0.8f
            children = intArrayOf(8)
        }
        box(8, 0f, 0f, 100f, 16f).parentId = 7
        box(9, 160f, 0f, 32f, 32f)
        scene.paint(2, 24f, glass = true)
        for (id in intArrayOf(6, 8, 9)) scene.paint(id, glass = true)
        view = ExactCanvasView(
            activity, scene, TextMeasurer(density),
            ImageStore(activity, activity.assets, HttpTransport({ error("no requests") }, false), { it }, {}),
            ExactVectorRenderer(activity.assets), ExactThemeState(),
            onPress = { _, _, _ -> }, onScrollReport = { _, _ -> },
            onGestureCommit = { _, _, _, _, _ -> }, onLocalScroll = { fields.sync(false) },
        )
        view.setBackgroundColor(Color.WHITE)
        content.addView(view)
        fields = ExactFieldHost(
            activity, activity.packageName, content, scene, view,
            onDispatchText = { _, _, _, _, _, _ -> error("unexpected edit") },
            onDispatchEnd = { _, _, _, _, _, _ -> error("unexpected submit") },
            onDispatchFocus = { _, _, _, _ -> },
        )
        fields.sync(false)
        activity.setContentView(content)
        if (Build.VERSION.SDK_INT >= 37 && Build.VERSION.SDK_INT_FULL >= 3_700_002) {
            blur = activity.windowManager.isCrossWindowBlurEnabled &&
                checkNotNull(activity.getSystemService(UiModeManager::class.java)).contrast <= 0f &&
                !checkNotNull(activity.getSystemService(AccessibilityManager::class.java)).isHighContrastTextEnabled
        }
        view.viewTreeObserver.registerFrameCommitCallback {
            val origin = IntArray(2)
            view.getLocationInWindow(origin)
            val crop = Rect(0, 0, image.width, image.height).apply { offset(origin[0], origin[1]) }
            PixelCopy.request(activity.window, crop, image, { status ->
                check(status == PixelCopy.SUCCESS) { "Glass capture failed with $status" }
                ready.countDown()
            }, view.handler)
        }
    }
    check(ready.await(5, TimeUnit.SECONDS)) { "Missing glass frame" }
    fun at(x: Int, y: Int) = image.getPixel(px(x), px(y))
    check(at(22, 42) == Color.BLACK && at(80, 56) == Color.GREEN) {
        "Glass corner ${at(22, 42).toUInt().toString(16)}, child ${at(80, 56).toUInt().toString(16)}"
    }
    val left = Color.green(at(76, 96))
    val right = Color.green(at(84, 96))
    check(if (blur) left in 10..110 && right in 10..110 else left == 0 && right == 0) {
        "Glass over a black and white edge with blur=$blur gave green channels $left and $right"
    }
    val faded = Color.green(at(92, 8))
    val grouped = Color.green(at(92, 24))
    check(faded in 50..52 && grouped in 50..52) {
        "Expected 20% white behind faded glass, got green=$faded on the panel and $grouped in the group"
    }
    fun checkExposure(visible: Boolean) = onMain {
        check((5 in fields.bindings) == visible) { "Expected the field under glass to be mounted=$visible" }
        check((4 in view.exposedAccessibilityIds()) == visible) {
            "Expected the button under the glass to be exposed=$visible"
        }
    }
    checkExposure(blur)
    if (blur) onMain {
        val edit = fields.bindings.getValue(5).view
        check(edit.requestFocus())
        scene.paint(2, 24f, glass = true)
        fields.sync(false)
        view.onSceneUpdated()
        check(fields.bindings[5]?.view === edit && edit.isFocused) { "Glass paint lost the focused editor" }
        check(4 in view.exposedAccessibilityIds())
        check(scene.nodes.getValue(2).sheetCardColor(Color.WHITE) == Color.TRANSPARENT) {
            "Tinted sheet has an opaque card before drawing"
        }
    }
    if (!toggleGlass) return
    check(blur) { "Start the settings probe with blur enabled and default contrast" }
    val panel = scene.nodes.getValue(2)
    onMain {
        panel.renderDirty = false
        activity.setContentView(View(activity))
        check(panel.renderDirty) { "Detaching the canvas must retire its blur" }
        activity.setContentView(content)
    }
    fun shell(command: String) = android.os.ParcelFileDescriptor.AutoCloseInputStream(
        uiAutomation.executeShellCommand(command),
    ).bufferedReader().use { it.readText().trim() }
    fun awaitPaint(key: String, enabled: Boolean) {
        val limit = SystemClock.uptimeMillis() + 5000
        while (true) {
            var painted = false
            onMain {
                painted = coverage.lastOrNull() == (!enabled to !enabled) && (5 in fields.bindings) == enabled
            }
            if (painted) break
            check(SystemClock.uptimeMillis() < limit) { "No repaint for $key with blur enabled=$enabled" }
            SystemClock.sleep(50)
        }
        checkExposure(enabled)
    }
    val settings = listOf(
        "global disable_window_blurs" to "1",
        "secure high_text_contrast_enabled" to "1",
    )
    for ((key, value) in settings) {
        check(shell("settings get $key") == "null") { "Use a fresh emulator with $key unset" }
        try {
            shell("settings put $key $value")
            awaitPaint(key, false)
        } finally {
            shell("settings delete $key")
        }
        awaitPaint(key, true)
    }
    onMain {
        check(coverage.all { (a, b) -> a == b }) { "Accessibility saw inconsistent coverage $coverage" }
    }
}
