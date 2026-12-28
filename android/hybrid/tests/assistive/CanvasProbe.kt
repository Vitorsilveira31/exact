package exact.android

import android.animation.ValueAnimator
import android.app.Activity
import android.app.Instrumentation
import android.app.UiModeManager
import android.content.Context
import android.content.Intent
import android.content.res.Configuration
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Rect
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.Drawable
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.view.InputDevice
import android.view.MotionEvent
import android.view.PixelCopy
import android.view.View
import android.view.WindowInsetsController
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityManager
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction
import android.widget.EditText
import android.widget.FrameLayout
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Locale
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.cos
import kotlin.math.hypot
import kotlin.math.roundToInt
import kotlin.math.sin

private const val ROLE_DESCRIPTION = "AccessibilityNodeInfo.roleDescription"

internal fun SceneState.paint(id: Int, radius: Float = 0f, glass: Boolean = false) {
    val delta = ByteBuffer.allocate(128 + roots.size * 4).order(ByteOrder.LITTLE_ENDIAN)
    delta.putLong(revision + 1).putInt(generation).put(0)
    delta.putInt(roots.size)
    for (root in roots) delta.putInt(root)
    delta.putInt(0).putInt(0).putInt(1)
    delta.putInt(id).put(MASK_PAINT.toByte()).putInt(if (glass) 0x80ff0000.toInt() else 0)
    repeat(8) { delta.putInt(0) }
    repeat(4) { delta.putFloat(radius) }
    repeat(4) { delta.putInt(0) }
    if (glass) delta.putInt(0x52554c42).putInt(1).putInt(id).putFloat(20f).putInt(Color.RED)
    applyDelta(delta.array().copyOf(delta.position()))
}

// Run in a separate process so the test reads the tree through Android's accessibility service.
class ProbeActivity : Activity() {
    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        val scene = SceneState()
        fun node(id: Int, parent: Int, vararg children: Int) = SceneNode(id).apply {
            parentId = parent
            this.children = children
            width = 200f
            height = 100f
            scene.nodes[id] = this
        }
        scene.roots = intArrayOf(1, 8)
        node(1, 0, 2, 9, 6, 7).apply {
            testId = "products"
            flags = FLAG_SCROLLS
            contentWidth = 360f
            contentHeight = 180f
        }
        node(2, 1, 3).apply {
            role = ROLE_BUTTON
            flags = FLAG_PRESSABLE
            width = 120f
        }
        node(3, 2, 4) // Layout only. The label's accessible parent is the button.
        fun label(id: Int, parent: Int, name: String) = node(id, parent).apply {
            kind = KIND_TEXT
            text = name
            fontSize = 18f
            textColor = android.graphics.Color.BLACK
            width = 96f
            height = 32f
        }
        fun SceneNode.rename(name: String) {
            text = name
            cachedLayout = null
            singleLineState = 0
            scene.markEnclosingRowDirty(id)
        }
        val add = label(4, 3, "Add")
        val link = node(9, 1, 5).apply {
            role = ROLE_LINK
            flags = FLAG_PRESSABLE
            x = 240f
            width = 120f
        }
        val details = label(5, 9, "Details")
        label(6, 1, "Shipping").y = 120f
        node(7, 1).apply {
            kind = KIND_FIELD
            text = "Quantity"
            fieldHints = FieldHints(0, 0)
            x = 160f
            y = 120f
            width = 64f
            height = 48f
        }
        scene.editableIds.add(7)
        label(8, 0, "Total").y = 160f
        lateinit var fields: ExactFieldHost
        val images = ImageStore(this, assets, HttpTransport({ error("no requests") }, false), { it }, {})
        // Exercise the system's translated link label without changing the device language.
        val french = createConfigurationContext(Configuration(resources.configuration).apply {
            setLocale(Locale.FRENCH)
        })
        lateinit var canvas: ExactCanvasView
        canvas = ExactCanvasView(
            french, scene, TextMeasurer(resources.displayMetrics.density), images,
            vectors = ExactVectorRenderer(assets),
            themeState = ExactThemeState(),
            onPress = { _, id, _ ->
                when (id) {
                    2 -> add.rename("Added")
                    link.id -> {
                        details.rename("Opened")
                        link.flags = FLAG_PRESSABLE or FLAG_DISABLED
                    }
                    else -> error("Unexpected press on $id")
                }
                scene.revision++
                canvas.onSceneUpdated()
            },
            onScrollReport = { _, _ -> },
            onGestureCommit = { _, _, _, _, _ -> },
            onLocalScroll = { fields.sync(false) },
        )
        val card = SheetCardLayout(
            this, null, canDrag = { false }, canDismiss = { false },
            isBlockedByPredictiveBack = { false }, resolveStopsPx = { intArrayOf() },
            availableHeightPx = { 0 }, onApplyHeightPx = {}, onDragDismiss = {},
        )
        card.mountCanvas(canvas, restoring = false)
        fields = ExactFieldHost(
            this, packageName, card.content, scene, canvas,
            onDispatchText = { _, _, _, _, _, _ -> error("unexpected edit") },
            onDispatchEnd = { _, _, _, _, _, _ -> error("unexpected submit") },
            onDispatchFocus = { _, _, _, _ -> },
        )
        fields.sync(false)
        setContentView(card)
    }
}

class CanvasProbe : Instrumentation() {
    internal var toggleGlass = false

    override fun onCreate(arguments: Bundle?) {
        toggleGlass = arguments?.getString("toggleGlass") == "true"
        start()
    }

    override fun onStart() {
        val run = runCatching {
            onMain {
                if (Build.VERSION.SDK_INT < 31) checkFallbackText()
                checkBoxClips(targetContext)
                checkSheetBars(targetContext)
                checkDefaultSheetDrag(targetContext)
                val inkErrors = mutableListOf<String>()
                for (dpi in listOf(160, 240, 320, 420, 560)) {
                    val config = Configuration().apply { densityDpi = dpi }
                    checkInputInk(targetContext.createConfigurationContext(config), inkErrors)
                }
                check(inkErrors.isEmpty()) { inkErrors.joinToString("\n") }
                checkFieldScrolling(targetContext)
                checkFieldScrolling(targetContext, sheet = true)
            }
            checkThinLines()
        checkImageBlur()
            checkWheel()
            checkFieldWheel()
            if (Build.VERSION.SDK_INT >= 30) checkStatusBars()
            uiAutomation.serviceInfo = uiAutomation.serviceInfo.apply {
                flags = flags or android.accessibilityservice.AccessibilityServiceInfo.FLAG_REQUEST_TOUCH_EXPLORATION_MODE
            }
            checkHardwareFrames()
            checkSelectMenu()
            checkPressFeedback()
            targetContext.startActivity(
                Intent(targetContext, ProbeActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
            )
            val button = checkNotNull(label("Add", focusedParent = true).parent) { "Missing virtual button parent" }
            check(button.className == "android.widget.Button" && button.text.toString() == "Add")
            check(button.isClickable && AccessibilityAction.ACTION_CLICK in button.actionList)
            check(!button.extras.containsKey(ROLE_DESCRIPTION))
            val products = checkNotNull(button.parent)
            val canvas = checkNotNull(label("Total").parent)
            check(products.isScrollable && products.parent == canvas)
            check(!canvas.isFocusable) { "A focusable canvas groups standalone labels into the host" }
            check(quantity()?.isVisibleToUser != true) { "Field below the viewport is visible" }
            check(button.performAction(AccessibilityNodeInfo.ACTION_CLICK))
            val start = checkNotNull(label("Added").parent?.parent)
            check(AccessibilityAction.ACTION_SCROLL_RIGHT in start.actionList)
            check(AccessibilityAction.ACTION_SCROLL_DOWN in start.actionList)
            check(AccessibilityAction.ACTION_SCROLL_LEFT !in start.actionList)
            check(start.performAction(AccessibilityAction.ACTION_SCROLL_RIGHT.id))
            val link = checkNotNull(label("Details").parent) { "Missing virtual link parent" }
            check(link.className == "android.widget.TextView" && link.text.toString() == "Details")
            val description = link.extras.getCharSequence(ROLE_DESCRIPTION)?.toString()
            check(description == "lien") { "Expected French link role, got $description" }
            check(link.isClickable && AccessibilityAction.ACTION_CLICK in link.actionList)
            check(link.parent == products)
            check(link.performAction(AccessibilityNodeInfo.ACTION_CLICK))
            val disabled = checkNotNull(label("Opened").parent)
            check(disabled.className == "android.widget.TextView")
            check(disabled.extras.getCharSequence(ROLE_DESCRIPTION)?.toString() == description)
            check(!disabled.isEnabled && !disabled.isClickable)
            check(AccessibilityAction.ACTION_CLICK !in disabled.actionList)
            check(!link.performAction(AccessibilityNodeInfo.ACTION_CLICK))
            val end = checkNotNull(disabled.parent)
            check(!button.performAction(AccessibilityNodeInfo.ACTION_CLICK)) // Scrolled out of view.
            check(AccessibilityAction.ACTION_SCROLL_LEFT in end.actionList)
            check(AccessibilityAction.ACTION_SCROLL_RIGHT !in end.actionList)
            check(!end.performAction(AccessibilityAction.ACTION_SCROLL_RIGHT.id))
            check(end.performAction(AccessibilityAction.ACTION_SCROLL_LEFT.id))
            val restored = checkNotNull(label("Added").parent?.parent)
            check(restored.performAction(AccessibilityAction.ACTION_SCROLL_DOWN.id))
            val bottom = checkNotNull(label("Shipping").parent)
            val editor = checkNotNull(quantity())
            val visible = Rect().also { editor.getBoundsInScreen(it) }
            val viewport = Rect().also { bottom.getBoundsInScreen(it) }
            check(editor.isVisibleToUser && viewport.contains(visible) && visible.right == viewport.right) {
                "Expected field clipped to $viewport, got $visible"
            }
            check(AccessibilityAction.ACTION_SCROLL_UP in bottom.actionList)
            check(!bottom.performAction(AccessibilityAction.ACTION_SCROLL_DOWN.id))
            check(bottom.performAction(AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD))
            label("Added")
        }
        val result = Bundle()
        result.putString("result", run.exceptionOrNull()?.stackTraceToString() ?: "passed")
        finish(if (run.isSuccess) Activity.RESULT_OK else Activity.RESULT_CANCELED, result)
    }

    internal fun onMain(block: () -> Unit) {
        var result: Result<Unit>? = null
        runOnMainSync { result = runCatching(block) }
        checkNotNull(result).getOrThrow()
    }

    internal fun checkThemeBars(window: android.view.Window, attached: Boolean) {
        check(window.decorView.isAttachedToWindow == attached)
        val status = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
        val navigation = WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
        val both = status or navigation
        val controller = checkNotNull(window.insetsController)
        for (dark in listOf(false, true)) {
            controller.setSystemBarsAppearance(if (dark) both else 0, both)
            window.applySystemBarAppearance(dark)
            if (attached) window.keepBarIcons { window.setAttributes(window.attributes) }
            val expected = if (attached) {
                if (dark) status else navigation
            } else if (dark) 0 else both
            val actual = controller.systemBarsAppearance and both
            check(actual == expected) { "Bar flags $actual, expected $expected for dark=$dark attached=$attached" }
        }
    }

    // A press in a stationary list should animate without recording the list each frame.
    private fun checkHardwareFrames() {
        val activity = startActivitySync(
            Intent(targetContext, Activity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
        )
        val ready = CountDownLatch(1)
        // Without animations a quick tap paints its layer once and clears it.
        val frames = CountDownLatch(if (ValueAnimator.areAnimatorsEnabled()) 4 else 2)
        var recordings = 0
        val counts = mutableListOf<Int>()
        val scene = SceneState()
        lateinit var view: ExactCanvasView
        try {
            onMain {
                scene.roots = intArrayOf(1)
                scene.nodes[1] = SceneNode(1).apply {
                    flags = FLAG_SCROLLS
                    width = 200f
                    height = 200f
                    contentHeight = 400f
                    children = intArrayOf(2)
                }
                scene.nodes[2] = SceneNode(2).apply {
                    parentId = 1
                    flags = FLAG_PRESSABLE
                    width = 96f
                    height = 48f
                    bgColor = Color.WHITE
                }
                view = ExactCanvasView(
                    activity, scene, TextMeasurer(activity.resources.displayMetrics.density),
                    ImageStore(activity, activity.assets, HttpTransport({ error("no requests") }, false), { it }, {}),
                    ExactVectorRenderer(activity.assets), ExactThemeState(),
                    onPress = { _, _, _ -> counts.add(0) }, onScrollReport = { _, _ -> },
                    onGestureCommit = { _, id, _, kind, payload ->
                        check(id == 2 && pointerPress(kind, payload))
                        val sample = payload.split(',')
                        check(sample.size == 6 && sample[0].toFloat() > 0 && sample[1].toFloat() > 0)
                        counts.add(sample[3].toInt())
                    },
                    onLocalScroll = {},
                )
                view.background = object : ColorDrawable(Color.WHITE) {
                    override fun draw(canvas: Canvas) {
                        recordings++
                        super.draw(canvas)
                    }
                }
                activity.setContentView(view)
                view.viewTreeObserver.registerFrameCommitCallback { ready.countDown() }
            }
            check(ready.await(5, TimeUnit.SECONDS)) { "Missing initial hardware frame" }
            val now = SystemClock.uptimeMillis()
            fun touch(at: Long, action: Int, x: Float = 12f, source: Int = InputDevice.SOURCE_TOUCHSCREEN) {
                val event = MotionEvent.obtain(at, at, action, x, 12f, 0)
                event.source = source
                try {
                    check(view.dispatchTouchEvent(event))
                } finally {
                    event.recycle()
                }
            }
            fun tap(at: Long) {
                touch(at, MotionEvent.ACTION_DOWN)
                touch(at, MotionEvent.ACTION_UP)
            }
            onMain {
                check(!pointerPress(ACTIVATE, "")) // An app-owned native view called events.press().
                check(recordings > 0)
                recordings = 0
                view.viewTreeObserver.addOnDrawListener { frames.countDown() }
                tap(now)
            }
            check(frames.await(5, TimeUnit.SECONDS)) { "Missing ripple frames" }
            onMain {
                check(counts == listOf(1) && recordings <= 1) {
                    "Click counts $counts, scene recordings during the ripple $recordings"
                }
                tap(now + 100)
                check(view.accessibilityNodeProvider.performAction(2, AccessibilityNodeInfo.ACTION_CLICK, null))
                val start = now + 140
                tap(start)
                touch(start + 10, MotionEvent.ACTION_DOWN)
                touch(start + 20, MotionEvent.ACTION_MOVE, 240f)
                touch(start + 30, MotionEvent.ACTION_UP, 240f)
                tap(start + 60)
                touch(start + 70, MotionEvent.ACTION_DOWN)
                touch(start + 80, MotionEvent.ACTION_CANCEL)
                tap(start + 90)
                touch(start + 100, MotionEvent.ACTION_DOWN, source = InputDevice.SOURCE_KEYBOARD)
                touch(start + 110, MotionEvent.ACTION_UP, source = InputDevice.SOURCE_KEYBOARD)
                tap(start + 120)
                check(counts == listOf(1, 2, 0, 1, 1, 1, 0, 1)) { "Click counts $counts" }
                if (ValueAnimator.areAnimatorsEnabled()) {
                    scene.entries.add(SceneEntry(1, 1, 0, 0f, 200f, 0, 0, 0, 0, true, false, false, isBackTop = true))
                    view.onPredictiveBackStarted(ExactPredictiveBack.EDGE_LEFT, 12f, false)
                    tap(start + 140)
                    view.cancelPredictiveBackImmediate()
                    tap(start + 180)
                    check(counts.size == 9 && counts.last() == 1) { "After predictive back: $counts" }
                }
            }
            checkGlassPixels(activity)
            onMain { checkGlyphShadow(activity) }
            checkInk(activity)
            checkNativeHoles(activity)
        } finally {
            onMain { activity.finish() }
        }
    }

    /** A module paints half its box. Removing the green behind it must uncover the page on the next frame. */
    private fun checkNativeHoles(activity: Activity) {
        val scene = SceneState()
        fun box(id: Int, vararg children: Int) = SceneNode(id).apply {
            parentId = id - 1
            this.children = children
            width = 120f
            height = 120f
            scene.nodes[id] = this
        }
        scene.roots = intArrayOf(1)
        val page = box(1, 2)
        val clip = box(2, 3).apply {
            clipEnabled = true
            clipW = width
            clipH = height
            radiusTL = 40f
            radiusBR = 24f
        }
        box(3).kind = KIND_NATIVE_VIEW
        scene.nativeViewIds = hashSetOf(3)
        lateinit var canvas: ExactCanvasView
        lateinit var host: ExactNativeViewHost
        var background: Drawable? = null
        val density = activity.resources.displayMetrics.density
        fun px(dp: Int) = (dp * density).roundToInt()
        val image = Bitmap.createBitmap(px(140), px(120), Bitmap.Config.ARGB_8888)
        val ready = CountDownLatch(1)
        onMain {
            background = activity.window.decorView.background
            val root = FieldScrollLayout(activity)
            canvas = probeCanvas(activity, scene)
            root.addView(canvas)
            activity.setContentView(root)
            host = ExactNativeViewHost(
                activity, activity.packageName, root, scene, canvas, onNativeEvent = { _, _, _, _, _ -> },
                moduleFactory = { context ->
                    object : ExactModule(context) {
                        override val views = mapOf("tile" to ExactNativeFactory { _, _, events ->
                            object : ExactNativeInstance(events) {
                                override val view = object : View(activity) {
                                    override fun onDraw(canvas: Canvas) {
                                        canvas.clipRect(0, 0, width / 2, height)
                                        canvas.drawColor(Color.RED)
                                    }
                                }
                                override fun setProps(props: Map<String, String>) {}
                            }
                        })
                    }
                },
            )
            host.shared.specs[3] = NativeViewSpec("tile", "{}")
            root.viewTreeObserver.registerFrameCommitCallback { ready.countDown() }
        }
        try {
            check(ready.await(10, TimeUnit.SECONDS))
            fun frame(label: String, change: () -> Unit) {
                val copied = CountDownLatch(1)
                var status = -1
                onMain {
                    change()
                    scene.nativeViewLayoutSeq++
                    host.sync(failClosed = true)
                    canvas.viewTreeObserver.registerFrameCommitCallback {
                        val origin = IntArray(2).also(canvas::getLocationInWindow)
                        val crop = Rect(0, 0, image.width, image.height).apply { offset(origin[0], origin[1]) }
                        PixelCopy.request(activity.window, crop, image, {
                            status = it
                            copied.countDown()
                        }, canvas.handler)
                    }
                    canvas.invalidate()
                }
                check(copied.await(10, TimeUnit.SECONDS) && status == PixelCopy.SUCCESS) { "Copy of $label failed ($status)" }
            }
            fun pixel(x: Int, y: Int) = image.getPixel(px(x), px(y))
            frame("green") { page.bgColor = Color.GREEN }
            check(pixel(90, 60) == Color.GREEN && pixel(30, 60) == Color.RED)
            val errors = mutableListOf<String>()
            for (step in 0..4) {
                frame("fade $step") {
                    if (step == 0) {
                        activity.window.setBackgroundDrawable(null)
                        canvas.becomeGround()
                        page.bgColor = 0
                    }
                    if (step == 3) {
                        clip.flags = FLAG_SCROLLS
                        clip.contentHeight = 240f
                        canvas.isDarkMode = true
                    }
                    clip.opacity = if (step == 1) 0.4f else 1f
                    page.opacity = if (step == 3) 0.4f else 1f
                }
                val ground = pixel(130, 60)
                val red = pixel(30, 60)
                if (red == ground) errors += "missing view at $step"
                if (step == 1 || step == 3) {
                    if (red == Color.RED) errors += "unfaded view at $step"
                } else if (red != Color.RED) errors += "faded view at $step"
                if (pixel(3, 3) != ground) errors += "square corner at $step"
                if (pixel(90, 60) != ground) errors += "old background at $step"
            }
            check(errors.isEmpty()) { errors.joinToString() }
        } finally {
            onMain {
                activity.window.setBackgroundDrawable(background)
                host.onDestroy()
            }
        }
    }

    // At rest the root replays a display list. A press paints around it and must leave it as it was.
    private fun checkPressFeedback() {
        val activity = startActivitySync(
            Intent(targetContext, Activity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
        )
        val density = activity.resources.displayMetrics.density
        fun px(dp: Int) = (dp * density).roundToInt()
        val drawn = CountDownLatch(1)
        lateinit var view: ExactCanvasView
        fun touch(action: Int) = onMain {
            val now = SystemClock.uptimeMillis()
            val event = MotionEvent.obtain(now, now, action, px(30).toFloat(), px(30).toFloat(), 0)
            try {
                check(view.dispatchTouchEvent(event))
            } finally {
                event.recycle()
            }
        }
        fun expect(state: String, margin: Int, face: Int) {
            SystemClock.sleep(500)
            val image = Bitmap.createBitmap(px(200), px(200), Bitmap.Config.ARGB_8888)
            val copied = CountDownLatch(1)
            onMain {
                val origin = IntArray(2).also(view::getLocationInWindow)
                val crop = Rect(0, 0, image.width, image.height).apply { offset(origin[0], origin[1]) }
                PixelCopy.request(activity.window, crop, image, { copied.countDown() }, view.handler)
            }
            check(copied.await(5, TimeUnit.SECONDS)) { "Missing $state capture" }
            val seen = listOf(25, 65, 100).map { image.getPixel(px(it), px(it)) }
            check(seen == listOf(margin, face, Color.GREEN)) {
                "The $state control painted ${seen.map { it.toUInt().toString(16) }}"
            }
        }
        try {
            onMain {
                val scene = SceneState()
                fun box(id: Int, inset: Float, size: Float, color: Int, vararg inside: Int) = SceneNode(id).also {
                    it.parentId = id - 1
                    it.x = inset
                    it.y = inset
                    it.width = size
                    it.height = size
                    it.bgColor = color
                    it.children = inside
                    scene.nodes[id] = it
                }
                scene.roots = intArrayOf(1)
                box(1, 0f, 200f, Color.BLUE, 2)
                val control = box(2, 20f, 160f, Color.WHITE, 3)
                control.flags = FLAG_PRESSABLE
                box(3, 70f, 20f, Color.GREEN)
                val style = ByteBuffer.allocate(14).put(0x1c).putFloat(1f).putFloat(0.5f).putInt(Color.RED)
                scene.readPress(control, style.rewind() as ByteBuffer)
                view = probeCanvas(activity, scene)
                activity.setContentView(view)
                view.viewTreeObserver.registerFrameCommitCallback { drawn.countDown() }
            }
            check(drawn.await(5, TimeUnit.SECONDS)) { "Missing press frame" }
            expect("resting", Color.WHITE, Color.WHITE)
            touch(MotionEvent.ACTION_DOWN)
            expect("held", Color.BLUE, Color.RED)
            touch(MotionEvent.ACTION_UP)
            expect("released", Color.WHITE, Color.WHITE)
        } finally {
            onMain { activity.finish() }
        }
    }

    private fun quantity() = uiAutomation.rootInActiveWindow
        ?.findAccessibilityNodeInfosByText("Quantity")?.singleOrNull { it.className == "android.widget.EditText" }

    internal fun label(text: String, focusedParent: Boolean = false): AccessibilityNodeInfo {
        val deadline = SystemClock.uptimeMillis() + 5000
        do {
            uiAutomation.rootInActiveWindow?.let { root ->
                find(root, text)?.let { if (!focusedParent || it.parent?.isAccessibilityFocused == true) return it }
            }
            SystemClock.sleep(50)
        } while (SystemClock.uptimeMillis() < deadline)
        error("No visible label $text with focusedParent=$focusedParent")
    }

    private fun find(node: AccessibilityNodeInfo, text: String): AccessibilityNodeInfo? {
        // A link and its text child both expose the same text as a TextView.
        if (node.childCount == 0 && node.className == "android.widget.TextView" && node.text?.toString() == text) {
            return node
        }
        for (i in 0 until node.childCount) {
            val child = node.getChild(i) ?: continue
            find(child, text)?.let { return it }
        }
        return null
    }
}

internal fun probeCanvas(context: Context, scene: SceneState) = ExactCanvasView(
    context, scene, TextMeasurer(context.resources.displayMetrics.density),
    ImageStore(context, context.assets, HttpTransport({ error("no requests") }, false), { it }, {}),
    ExactVectorRenderer(context.assets), ExactThemeState(),
    onPress = { _, _, _ -> }, onScrollReport = { _, _ -> },
    onGestureCommit = { _, _, _, _, _ -> }, onLocalScroll = {},
)

/** [box] is 64 dp wide and high at the origin and has no other paint. */
private fun checkBorderPatterns(context: Context, scene: SceneState, box: SceneNode, density: Float, draw: () -> Bitmap) {
    val dotted = 4
    val dashed = 5
    var pixels = draw()
    fun ink(x: Float, y: Float) = pixels.getPixel((x * density).toInt(), (y * density).toInt())
    fun drawSides(top: Int, right: Int, bottom: Int, left: Int, width: Float = 8f, topWidth: Float = width) {
        val row = ByteBuffer.allocate(6).order(ByteOrder.BIG_ENDIAN).put(0x21)
            .putInt(top or (right shl 8) or (bottom shl 16) or (left shl 24))
        row.rewind()
        val before = scene.borderPattern(box)
        box.renderDirty = false
        with(scene) { readBorderPattern(box, row) }
        check(box.renderDirty == (scene.borderPattern(box) != before)) { "A new pattern has to repaint the row" }
        box.borderTop = topWidth
        box.borderRight = width
        box.borderBottom = width
        box.borderLeft = width
        pixels = draw()
    }
    /** Whether each point along the top side has ink, and that the other sides look the same. */
    fun expectSides(depth: Float, vararg points: Pair<Float, Boolean>) {
        for ((at, inked) in points) {
            val sides = listOf(ink(at, depth), ink(64 - depth, at), ink(at, 64 - depth), ink(depth, at))
            check(sides.all { it == if (inked) Color.RED else Color.TRANSPARENT }) { "At $at: $sides, expected ink: $inked" }
        }
    }
    fun tint(color: Int) {
        box.borderColorTop = color
        box.borderColorRight = color
        box.borderColorBottom = color
        box.borderColorLeft = color
    }
    tint(Color.RED)

    drawSides(dashed, dashed, dashed, dashed)
    // Three dashes of 16 with gaps of 8 start and end at the corners.
    expectSides(4f, 12f to true, 20f to false, 32f to true, 44f to false, 52f to true)
    drawSides(dotted, dotted, dotted, dotted)
    // Five round dots, 14 apart.
    expectSides(4f, 4f to true, 11f to false, 18f to true, 25f to false, 32f to true, 60f to true)
    expectSides(0.6f, 0.6f to false, 18f to true, 23f to false)
    drawSides(dotted, dotted, dotted, dotted, width = 1f)
    // Dots this small are squares and start at the far end.
    expectSides(0.5f, 63.5f to true, 62.5f to false, 61.5f to true)

    // The container of a native view draws its own border.
    val container = ExactNativeContainer(context)
    val size = (64 * density).toInt()
    container.layout(0, 0, size, size)
    val width = 8 * density
    container.setBorder(width, width, width, width, Color.RED, Color.RED, Color.RED, Color.RED)
    val patterns = dashed or (dashed shl 8) or (dashed shl 16) or (dashed shl 24)
    container.setBorderPatterns(patterns)
    pixels = Bitmap.createBitmap(size, size, Bitmap.Config.ARGB_8888).also { container.draw(Canvas(it)) }
    expectSides(4f, 12f to true, 20f to false, 32f to true)

    // Each side keeps its own pattern and ink up to the diagonal of the corner.
    box.borderColorLeft = Color.BLUE
    drawSides(dashed, 0, 0, 0)
    check(ink(6f, 2f) == Color.RED && ink(2f, 6f) == Color.BLUE) { "The corner of two inks" }
    check(ink(20f, 4f) == Color.TRANSPARENT && ink(4f, 20f) == Color.BLUE) { "A solid side beside dashes" }
    box.borderColorLeft = Color.RED
    // Solid sides in one ink meet without a line, and translucent dashes do not add up.
    drawSides(dotted, dotted, 0, 0)
    check(listOf(2f, 4f, 6f).all { ink(it, 64 - it) == Color.RED }) { "A line between two solid sides" }
    // Dots and dashes in one ink meet at the diagonal of the corner.
    drawSides(dotted, dashed, dashed, dashed)
    check(ink(7.4f, 0.5f) == Color.TRANSPARENT && ink(0.5f, 7.4f) == Color.RED) { "The corner of dots and dashes" }
    check(listOf(2f, 3f, 5f).all { ink(it, it) == Color.RED }) { "A line across a dot" }
    // Dots wider than the dashes beside them would show in a gap.
    drawSides(dotted, dashed, dashed, dashed, width = 4f, topWidth = 16f)
    check(ink(1f, 10f) == Color.TRANSPARENT && ink(8f, 10f) == Color.RED) { "Wide dots over a gap" }
    tint(0x80FF0000.toInt())
    drawSides(dashed, dashed, dashed, dashed)
    check(listOf(2f, 4f, 6f).all { ink(it, it) == ink(12f, 4f) }) { "Translucent dashes add up at a corner" }
    tint(Color.RED)

    // A corner narrower than the border has no inner curve, so straight dashes fill it.
    box.radiusTL = 4f
    drawSides(dashed, dashed, dashed, dashed)
    check(ink(1.6f, 1.6f) == Color.RED && ink(0.4f, 0.4f) == Color.TRANSPARENT) { "A corner narrower than the border" }
    check(ink(20f, 4f) == Color.TRANSPARENT && ink(32f, 4f) == Color.RED) { "Dashes beside a narrow corner" }

    // A straight side ends in a whole dash beside sides that follow a curve.
    box.radiusTL = 24f
    box.radiusTR = 24f
    drawSides(dashed, dashed, dashed, dashed)
    check(listOf(2f, 4f, 6f).all { ink(it, 64 - it) == Color.RED }) { "A line between a curved and a straight side" }
    // Straight dots add nothing to the gaps of a curved side.
    fun corner() = (1..3).flatMap { x ->
        (x + 1..7).flatMap { listOf(ink(x.toFloat(), 64f - it), ink(64f - x, 64f - it)) }
    }.map { it == Color.RED }
    for (radius in 9..24 step 3) {
        box.radiusTL = radius.toFloat()
        box.borderColorBottom = Color.BLUE
        drawSides(dashed, dashed, dotted, dashed)
        val cut = corner()
        box.borderColorBottom = Color.RED
        drawSides(dashed, dashed, dotted, dashed)
        check(corner() == cut) { "Dots over a curved side: ${corner()}, expected: $cut" }
    }

    // The dashes follow a rounded outline without ink outside its ring.
    box.radiusTL = 24f
    box.radiusTR = 24f
    box.radiusBR = 24f
    box.radiusBL = 24f
    for ((bottom, topWidth) in listOf(dashed to 8f, 0 to 8f, dashed to 20f)) {
        drawSides(dashed, dashed, bottom, dashed, topWidth = topWidth)
        for (x in 0..23) for (y in 0..23) {
            val outside = hypot(23.5f - x, 23.5f - y) > 24.5f
            check(!outside || ink(x + 0.5f, y + 0.5f) == Color.TRANSPARENT) { "Ink at ($x, $y), outside the corner" }
        }
        check(ink(32f, 32f) == Color.TRANSPARENT) { "Ink inside the border" }
        val top = (24..40).map { ink(it.toFloat(), 4f) }
        check(topWidth > 8f || Color.RED in top && Color.TRANSPARENT in top) { "A rounded side without dashes: $top" }
        if (bottom == 0) check((24..40).all { ink(it.toFloat(), 60f) == Color.RED }) { "A solid side has gaps" }
        // Below a wider top the other sides are alike, so a dash runs through a corner between them unbroken.
        if (topWidth > 8f) for (side in listOf(-1, 1)) {
            val curve = (0..90).map {
                val angle = it * PI.toFloat() / 180
                ink(32 + side * (8 + 20 * sin(angle)), 40 + 20 * cos(angle)) == Color.RED
            }
            check((3..87).none { !curve[it] && curve[it - 3] && curve[it + 3] }) { "A line across a dash: $curve" }
        }
    }

    // Only the neighbours of a wide side have wider dashes at the corner.
    drawSides(dashed, dashed, dashed, dashed, topWidth = 40f)
    val bottom = (16..48).map { ink(it.toFloat(), 60f) }
    check(Color.TRANSPARENT in bottom && Color.RED in bottom) { "Ink of the other sides at the bottom: $bottom" }

    scene.removeBorderPattern(box)
    box.borderTop = 0f
    box.borderRight = 0f
    box.borderBottom = 0f
    box.borderLeft = 0f
    box.radiusTL = 0f
    box.radiusTR = 0f
    box.radiusBR = 0f
    box.radiusBL = 0f
}

private fun checkFallbackText() {
    val density = 1.5f
    val label = SceneNode(1).apply {
        text = "Delete"
        fontSize = 16f
    }
    val paint = TextMeasurer(density).drawPaintFor(label, Color.WHITE)
    fun width(at: Float) = ByteBuffer.wrap(
        Tier2Shaper(density = at).shapeRun(
            label.text, 0, label.text.length, "sans-serif", label.fontSize, 400, false, "en-US", false,
        ),
    ).order(ByteOrder.LITTLE_ENDIAN).float
    val measured = width(density) * density
    val drawn = paint.measureText(label.text)
    check(kotlin.math.abs(measured - drawn) < 0.5f) { "Delete measured $measured px but draws at $drawn px" }
    for (invalid in listOf(0f, -1f, Float.NaN)) {
        check(width(invalid) == width(1f)) { "Density $invalid gives width ${width(invalid)}" }
    }
    val (ascent, descent) = Tier2Shaper(density = density).fontMetrics("sans-serif", label.fontSize, 400)
    val font = paint.fontMetrics
    check(kotlin.math.abs(ascent * density + font.ascent) < 0.01f && kotlin.math.abs(descent * density - font.descent) < 0.01f) {
        "The metrics are $ascent and $descent, drawn at ${font.ascent} and ${font.descent} px"
    }
}

private fun checkBoxClips(context: Context) {
    val density = context.resources.displayMetrics.density
    fun px(dp: Int) = (dp * density).roundToInt()
    val scene = SceneState()
    scene.roots = intArrayOf(1, 3, 5, 10, 12, 14, 16, 19)
    fun box(boxId: Int, left: Float) = SceneNode(boxId).apply {
        x = left
        width = 64f
        height = 64f
        radiusTL = 32f
        radiusTR = 32f
        radiusBR = 32f
        radiusBL = 32f
        clipEnabled = true
        clipW = width
        clipH = height
        children = intArrayOf(boxId + 1)
        scene.nodes[boxId] = this
        scene.nodes[boxId + 1] = SceneNode(boxId + 1).apply {
            parentId = boxId
            width = 64f
            height = 64f
            bgColor = Color.BLUE
        }
    }
    box(1, 0f).children = intArrayOf(2, 18)
    scene.nodes[18] = SceneNode(18).apply {
        kind = KIND_BUTTON
        parentId = 1
        flags = FLAG_PRESSABLE
        width = 8f
        height = 8f
        bgColor = Color.RED
    }
    box(3, 64f).clipEnabled = false
    box(5, 128f).apply {
        radiusTL = Float.MAX_VALUE
        radiusTR = 0f
        radiusBR = 0f
        radiusBL = Float.MAX_VALUE
        borderLeft = 16f
        borderTop = 8f
        clipX = borderLeft
        clipY = borderTop
        clipW = width - clipX
        clipH = height - clipY
    }
    box(10, 192f).apply {
        radiusBR = 0f
        radiusBL = 0f
        borderTop = 8f
        borderRight = 8f
        borderBottom = 8f
        borderLeft = 8f
        borderColorTop = Color.RED
        borderColorRight = Color.RED
        borderColorBottom = Color.RED
        borderColorLeft = Color.RED
        clipX = 8f
        clipY = 8f
        clipW = 48f
        clipH = 48f
    }
    box(12, 256f).apply {
        borderLeft = 16f
        borderColorLeft = Color.RED
        clipX = 16f
        clipW = 48f
    }
    box(14, 320f).apply {
        borderRight = 48f
        borderColorRight = Color.RED
        clipW = width - borderRight
    }
    val uneven = box(16, 384f).apply {
        radiusTL = 60f
        radiusTR = 4f
        radiusBR = 4f
        radiusBL = 4f
        borderLeft = 4f
        borderTop = 4f
        borderRight = 40f
        borderColorLeft = Color.RED
        borderColorTop = Color.RED
        borderColorRight = Color.RED
        clipX = 4f
        clipY = 4f
        clipW = 20f
        clipH = 60f
    }
    box(19, 448f).apply {
        radiusTL = 30f
        radiusTR = 10f
        radiusBR = 0f
        radiusBL = 0f
        radiiY = floatArrayOf(10f, 30f, 0f, 0f)
    }
    for (id in listOf(2, 4, 6, 11, 13, 15, 17, 20)) scene.nodes.getValue(id).flags = FLAG_PRESSABLE
    fun canvas(scene: SceneState) = probeCanvas(context, scene)
    val view = canvas(scene)
    val pixels = Bitmap.createBitmap(px(512), px(64), Bitmap.Config.ARGB_8888)
    view.layout(0, 0, pixels.width, pixels.height)
    view.draw(Canvas(pixels))
    val ax = view.accessibilityNodeProvider as CanvasAccessibility
    check(ax.createAccessibilityNodeInfo(18) == null) { "Clipped button in the accessibility tree" }
    check(!ax.performAction(18, AccessibilityNodeInfo.ACTION_CLICK, null))
    check(ax.performAction(2, AccessibilityNodeInfo.ACTION_CLICK, null))
    fun expectPixel(x: Int, y: Int, color: Int) {
        val actual = pixels.getPixel(px(x), px(y))
        check(actual == color) { "At ($x, $y) expected $color, got $actual" }
    }
    fun expect(x: Int, y: Int, color: Int) {
        expectPixel(x, y, color)
        val button = if (color == Color.BLUE) scene.roots[x / 64] + 1 else 0
        val hit = hitTestScene(scene, 0, { null }, x.toFloat(), y.toFloat())
        check(hit.pressableId == button) { "At ($x, $y) hit ${hit.pressableId}, expected $button" }
        val explored = ax.getVirtualViewAt(x * density, y * density)
        check(explored == button || button == 0 && scene.nodes[explored]?.isPressable != true) {
            "At ($x, $y) explored $explored, expected button $button"
        }
    }
    expect(32, 32, Color.BLUE)
    expect(96, 32, Color.BLUE)
    for (x in listOf(2, 62)) for (y in listOf(2, 62)) {
        expect(x, y, Color.TRANSPARENT)
        expect(64 + x, y, Color.BLUE)
    }
    // The inner corner is 56 by 56, though the box inside the border is only 20 wide. The child and an inset
    // shadow keep to its curve.
    expect(384 + 22, 15, Color.RED)
    expect(384 + 22, 22, Color.BLUE)
    scene.nodes.getValue(17).bgColor = 0
    val shade = ByteBuffer.allocate(22).put(0x81.toByte()).putFloat(0f).putFloat(0f).putFloat(0f).putFloat(64f).putInt(Color.GREEN)
    with(scene) { readShadow(uneven, shade.apply { rewind() }) }
    view.draw(Canvas(pixels))
    expectPixel(384 + 22, 15, Color.RED)
    expectPixel(384 + 22, 22, Color.GREEN)
    // The corners are 30 by 10 and 10 by 30.
    expect(448 + 3, 3, Color.TRANSPARENT)
    expect(448 + 9, 5, Color.BLUE)
    expect(448 + 61, 3, Color.TRANSPARENT)
    expect(448 + 59, 9, Color.BLUE)
    // Both left corners fit at 32 dp. The top-left inner arc has radii (16, 24).
    expect(128 + 18, 10, Color.TRANSPARENT)
    expect(128 + 22, 16, Color.BLUE)
    expect(128 + 2, 32, Color.TRANSPARENT)
    expect(128 + 62, 10, Color.BLUE)
    // The border curves with the two top corners and stays square at the bottom.
    for (x in listOf(2, 62)) {
        expect(192 + x, 2, Color.TRANSPARENT)
        expect(192 + x, 62, Color.RED)
    }
    for (x in listOf(12, 52)) expect(192 + x, 12, Color.RED)
    expect(192 + 18, 18, Color.BLUE)
    // A left border alone ends on an inner arc with radii (16, 32).
    expect(256 + 2, 2, Color.TRANSPARENT)
    expect(256 + 18, 8, Color.RED)
    expect(256 + 22, 16, Color.BLUE)
    expect(256 + 60, 32, Color.BLUE)
    // The left corners do not fit in the remaining 16 dp. Neither the child nor the border may leak.
    expect(320 + 8, 4, Color.TRANSPARENT)
    expect(320 + 8, 32, Color.BLUE)
    expect(320 + 48, 32, Color.RED)

    scene.nodes.getValue(5).apply {
        flags = FLAG_SCROLLS
        contentHeight = 128f
        scrollY = 16f
    }
    pixels.eraseColor(Color.TRANSPARENT)
    view.draw(Canvas(pixels))
    expect(128 + 18, 10, Color.TRANSPARENT)
    expect(128 + 22, 16, Color.BLUE)
    expect(128 + 32, 56, Color.TRANSPARENT)

    val probe = StatusProjection()
    val paint = CanvasPrimitives(density, TextMeasurer(density), ExactVectorRenderer(context.assets), ExactThemeState())
    val root = scene.nodes.getValue(1)
    val badge = scene.nodes.getValue(18)
    scene.readStatus(root, ByteBuffer.wrap(byteArrayOf(0x41)))
    scene.readStatus(badge, ByteBuffer.wrap(byteArrayOf(0x40)))
    fun light() = probe.resolve(scene, view, paint, px(16))
    check(light() == true) // The rounded corner clips the whole badge.
    badge.x = 28f
    check(light() == false)
    val tail = ByteBuffer.allocate(37).putInt(0x45585446)
        .put(1).putInt(0).putInt(1).putInt(badge.id)
        .putFloat(0f).putFloat(24f).putFloat(0f).putFloat(0f).putFloat(0f)
    tail.flip()
    check(scene.transforms.applyTail(tail, scene))
    check(light() == true) { "Translated badge still controls the status bar" }
    scene.transforms.clear()

    view.offsetTopAndBottom(px(16))
    check(light() == false) { "Missed the first safe pixel" }
    badge.y = 2f
    check(light() == true) { "Counted the status inset twice" }
    view.offsetTopAndBottom(-px(16))
    check(light() == false)
    badge.y = 0f
    root.flags = FLAG_SCROLLS
    // Supply the samples normally delivered by the native gesture engine.
    fun field(owner: Any, name: String) =
        owner.javaClass.getDeclaredField(name).apply { isAccessible = true }.get(owner)
    val gestures = checkNotNull(field(view, "gestures"))
    @Suppress("UNCHECKED_CAST")
    val heights = field(gestures, "sheets") as MutableMap<Int, Int>
    @Suppress("UNCHECKED_CAST")
    val samples = field(gestures, "transforms") as MutableMap<Int, GestureController.TransformState>
    samples[99] = GestureController.TransformState().apply { heightOverride = 0f }
    for (id in listOf(root.id, badge.id)) {
        heights[id] = 99
        check(light() == (if (id == root.id) null else true)) { "Ignored height override on $id" }
        heights.clear()
    }
    @Suppress("UNCHECKED_CAST")
    val photos = field(gestures, "photos") as MutableMap<Int, Int>
    photos[badge.id] = 99
    samples[99] = GestureController.TransformState().apply { ty = 24f }
    check(light() == true) { "Dragged badge still controls the status bar" }
    photos.clear()
    samples.clear()
    root.scrollY = 12f
    check(light() == true)
    scene.removeStatus(root)
    check(light() == null)

    scene.roots = intArrayOf(1)
    root.flags = 0
    root.children = SceneNode.EMPTY_INTS
    root.opacity = 0.5f
    fun layer(ink: Int, x: Float = 0f, blur: Float = 0f, spread: Float = 0f, y: Float = 0f, inset: Boolean = false) =
        ByteBuffer.allocate(21).put(if (inset) 0x81.toByte() else 0x80.toByte())
            .putFloat(x).putFloat(y).putFloat(blur).putFloat(spread).putInt(ink).array()
    fun drawShadows(box: SceneNode, vararg layers: ByteArray) {
        val stamp = ByteBuffer.allocate(21 * layers.size + 1)
        for (layer in layers) stamp.put(layer)
        stamp.rewind()
        with(scene) {
            readShadow(box, stamp)
            indexShadows(false)
        }
        pixels.eraseColor(Color.TRANSPARENT)
        view.draw(Canvas(pixels))
    }
    fun drawShadow(blur: Float, spread: Float = 0f, x: Float = 16f, y: Float = 0f, box: SceneNode = root) =
        drawShadows(box, layer(Color.RED, x, blur, spread, y))
    drawShadow(0f)
    expectPixel(32, 32, Color.TRANSPARENT)
    expectPixel(72, 2, Color.TRANSPARENT)
    fun shadowAlpha() = Color.alpha(pixels.getPixel(px(72), px(32)))
    check(shadowAlpha() in 127..128) { "Shadow alpha was ${shadowAlpha()}" }
    drawShadow(4f)
    check(shadowAlpha() in 124..128) { "Blurred shadow alpha was ${shadowAlpha()}" }

    // Fit the top radii to 56 and 8 before spreading. Only the small corner tapers.
    root.opacity = 1f
    root.radiusTL = 448f
    root.radiusTR = 64f
    root.radiusBL = 0f
    root.radiusBR = 0f
    drawShadow(0f, spread = 32f, x = 128f, y = 32f)
    expectPixel(123, 27, Color.RED)
    expectPixel(214, 10, Color.RED)
    expectPixel(220, 4, Color.TRANSPARENT)

    root.radiusTL = 0f
    root.radiusTR = 0f
    // A positive spread must leave a soft edge on both sides of the face.
    for (inset in listOf(false, true)) {
        drawShadows(root, layer(Color.RED, blur = 8f, spread = 16f, inset = inset))
        val edge = if (inset) 48 else 80
        val alpha = Color.alpha(pixels.getPixel(px(edge), px(32)))
        check(alpha in 100..150) { "Spread edge alpha was $alpha, inset=$inset" }
        expectPixel(32, 32, Color.TRANSPARENT)
        expectPixel(if (inset) 72 else 56, 32, Color.TRANSPARENT)
    }
    // On the side that the shadow leaves, the caster must not show along the rounded edge.
    // The rows leave out the ink that an inset blur has at the top and bottom edges.
    root.radiusTL = 16f
    root.radiusTR = 16f
    root.radiusBL = 16f
    root.radiusBR = 16f
    for (inset in listOf(false, true)) {
        drawShadows(root, layer(Color.RED, x = 24f, blur = 6f, inset = inset))
        val far = if (inset) px(44) until px(64) else 0 until px(12)
        val stain = far.maxOf { x -> (px(11)..px(53)).maxOf { y -> Color.alpha(pixels.getPixel(x, y)) } }
        check(stain == 0) { "The caster left alpha $stain on the far side, inset=$inset" }
        val ink = Color.alpha(pixels.getPixel(px(if (inset) 12 else 72), px(32)))
        check(ink == 255) { "The offset shadow has alpha $ink, inset=$inset" }
    }
    root.radiusTL = 0f
    root.radiusTR = 0f
    root.radiusBL = 0f
    root.radiusBR = 0f
    // The first layer covers the second, and an opaque ink stays opaque inside its blur.
    drawShadows(root, layer(Color.RED, x = 16f, blur = 2f), layer(Color.BLUE, x = 16f, spread = 8f))
    expectPixel(32, 32, Color.TRANSPARENT)
    expectPixel(72, 32, Color.RED)
    expectPixel(86, 32, Color.BLUE)

    // Inset layers cover the background from the padding edge inwards, never the border's room.
    root.bgColor = Color.GREEN
    root.borderLeft = 8f
    drawShadows(root, layer(Color.RED, x = 8f, inset = true), layer(Color.BLUE, x = 16f, inset = true))
    check(!scene.shadowBranch(root)) { "An inset shadow stays in its box" }
    for ((x, ink) in listOf(4 to Color.GREEN, 12 to Color.RED, 20 to Color.BLUE, 40 to Color.GREEN)) expectPixel(x, 32, ink)
    expectPixel(72, 32, Color.TRANSPARENT)
    // Spread narrows the opening to nothing. Rounded corners keep the ink inside.
    root.radiusTL = 32f
    drawShadows(root, layer(Color.RED, spread = 40f, inset = true))
    expectPixel(2, 2, Color.TRANSPARENT)
    expectPixel(36, 32, Color.RED)
    root.bgColor = 0
    root.borderLeft = 0f
    root.radiusTL = 0f
    drawShadows(root, layer(Color.RED, blur = 16f, inset = true))
    val fall = listOf(0, 4, 12, 32).map { Color.alpha(pixels.getPixel((it * density).toInt(), (32 * density).toInt())) }
    check(fall[0] in 100..140 && fall[1] in 20 until fall[0] && fall[2] < fall[1] && fall[3] == 0) {
        "An inset blur falls from half its ink at the edge to none: $fall"
    }

    scene.removeShadow(root)
    checkBorderPatterns(context, scene, root, density) {
        pixels.eraseColor(Color.TRANSPARENT)
        view.draw(Canvas(pixels))
        pixels
    }
    root.children = intArrayOf(badge.id)
    root.clipEnabled = false
    root.opacity = 0.5f
    drawShadow(0f, x = 40f, y = 28f, box = badge)
    check(scene.shadowBranch(root)) { "A bounded layer would clip the child shadow" }
    check(shadowAlpha() in 127..128) { "Translucent parent clipped the child shadow" }
    root.opacity = 1f
    root.flags = FLAG_SCROLLS
    root.scrollY = 0f
    root.contentHeight = 160f
    // The caster is beyond the usual 64 dp scroll margin. Its shadow is in the viewport.
    badge.y = 140f
    drawShadow(0f, x = 0f, y = -128f, box = badge)
    expectPixel(32, 16, Color.RED)

    val changing = SceneState().apply {
        roots = intArrayOf(1)
        nodes[1] = SceneNode(1).apply {
            width = 100f
            height = 100f
            clipEnabled = true
            clipW = width
            clipH = height
            children = intArrayOf(2)
        }
        nodes[2] = SceneNode(2).apply {
            parentId = 1
            kind = KIND_TEXT
            width = 100f
            height = 100f
            clipEnabled = true
            clipW = width
            clipH = height
            fontSize = 9f
            children = intArrayOf(3)
        }
        nodes[3] = SceneNode(3).apply {
            parentId = 2
            kind = KIND_TEXT
            role = ROLE_BUTTON
            flags = FLAG_PRESSABLE
            text = "X"
            fontSize = 9f
        }
    }
    val changingView = canvas(changing)
    changingView.layout(0, 0, px(100), px(100))
    val changingAx = changingView.accessibilityNodeProvider as CanvasAccessibility
    fun expectInline(visible: Boolean) {
        check(changingAx.createAccessibilityNodeInfo(2) != null)
        check((changingAx.createAccessibilityNodeInfo(3) != null) == visible)
        check((changingAx.getVirtualViewAt(3f * density, 5f * density) == 3) == visible)
        check((hitTestScene(changing, 0, { null }, 3f, 5f).pressableId == 3) == visible)
        check(changingAx.performAction(3, AccessibilityNodeInfo.ACTION_CLICK, null) == visible)
    }
    expectInline(true)
    // A paint delta can reveal or hide a button without changing a box. Its paragraph cuts it, as the outer box does.
    for (id in 1..2) for (radius in listOf(50f, 0f)) {
        changing.enableAccessibilityTracking()
        changing.paint(id, radius)
        check(changing.axTopologyChanged)
        changingView.onSceneUpdated()
        expectInline(radius == 0f)
    }

    // The row fits the port but the item overflows it by more than the culling margin.
    scene.roots = intArrayOf(7)
    scene.nodes[7] = SceneNode(7).apply {
        flags = FLAG_SCROLLS
        width = 64f
        height = 64f
        contentWidth = 320f
        children = intArrayOf(8)
    }
    val row = box(8, 0f)
    row.parentId = 7
    row.clipEnabled = false
    scene.nodes.getValue(9).apply {
        x = 256f
        testId = "item"
    }
    val reveal = ByteBuffer.allocate(24).putInt(9).putInt(1).putInt(0).putInt(2).putLong(0)
    view.revealRows(reveal.apply { flip() }, finalBatch = true)
    pixels.eraseColor(Color.TRANSPARENT)
    view.draw(Canvas(pixels))
    expectPixel(32, 32, Color.BLUE)
    check(CanvasAccessibility.hitVirtualAt(scene, 32f, 32f, 64f, 64f) == 9)

    // The window can reuse its pixels after the page shrinks above the keyboard.
    val page = SceneNode(21).apply {
        width = pixels.width / density
        height = 32f
        bgColor = Color.WHITE
        children = intArrayOf(22)
    }
    val composer = SceneNode(22).apply {
        parentId = page.id
        width = 64f
        height = 16f
        y = 16f
        bgColor = Color.RED
    }
    scene.roots = intArrayOf(page.id)
    scene.nodes[page.id] = page
    scene.nodes[composer.id] = composer
    pixels.eraseColor(Color.TRANSPARENT)
    view.draw(Canvas(pixels))
    expectPixel(32, 40, Color.TRANSPARENT)
    page.height = 64f
    composer.y = 48f
    view.draw(Canvas(pixels))
    expectPixel(32, 56, Color.RED)
    page.height = 32f
    composer.y = 16f
    view.draw(Canvas(pixels))
    expectPixel(32, 24, Color.RED)
    expectPixel(32, 56, Color.WHITE)

    // A new page can reuse the same node ID without ever filling the canvas.
    page.mountedAt++
    pixels.eraseColor(Color.TRANSPARENT)
    view.draw(Canvas(pixels))
    expectPixel(32, 24, Color.RED)
    expectPixel(32, 56, Color.TRANSPARENT)

    // Once the window has no background, this canvas paints what no page covers.
    view.becomeGround()
    page.bgColor = 0
    view.draw(Canvas(pixels))
    expectPixel(32, 8, ExactThemeState().surfaceArgb(false))
    expectPixel(32, 56, ExactThemeState().surfaceArgb(false))
}

@Suppress("DEPRECATION")
private fun checkSheetBars(context: Context) {
    val window = checkNotNull(android.app.Dialog(context).window)
    window.applyEdgeToEdge(Color.TRANSPARENT)
    check(!window.isNavigationBarContrastEnforced)
    val backdrop = FrameLayout(context)
    val modern = Build.VERSION.SDK_INT >= 30
    val status = if (modern) WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS else View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR
    val navigation = if (modern) WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS else View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR
    fun checkIcons(dark: Boolean, ground: Int, expected: Int) {
        val luminance = if (ground == Color.TRANSPARENT) null else Color.luminance(ground)
        val bars = sheetBars(SheetBarInsets(2, 2), 2, luminance, narrow = true, darkMode = dark, attached = false)
        backdrop.applySheetBars(window, bars)
        val appearance = if (modern) {
            checkNotNull(window.insetsController).systemBarsAppearance
        } else {
            val flags = window.decorView.systemUiVisibility
            check(flags and View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION != 0)
            flags
        }
        check(appearance and (status or navigation) == expected)
    }
    checkIcons(true, Color.WHITE, navigation)
    val pixels = Bitmap.createBitmap(4, 4, Bitmap.Config.ARGB_8888)
    backdrop.layout(0, 0, 4, 4)
    backdrop.draw(Canvas(pixels))
    check(pixels.getPixel(0, 1) == Color.TRANSPARENT && Color.red(pixels.getPixel(0, 2)) == 255)
    checkIcons(false, Color.BLACK, status)
    check(backdrop.background == null)
    checkIcons(false, Color.TRANSPARENT, status or navigation)
    checkIcons(true, Color.TRANSPARENT, 0)
}

internal fun checkDefaultSheetDrag(context: Context) {
    val density = context.resources.displayMetrics.density
    fun px(dp: Int) = (dp * density).roundToInt()
    val state = SheetDetentState().apply { sync("", GRABBER_AUTO) }
    val available = px(800)
    val stops = state.resolveStopsPx(106f, available, density)
    var height = stops.single()
    var requests = 0
    val card = SheetCardLayout(
        context, state, canDrag = { state.canDrag }, canDismiss = { state.canDismiss },
        isBlockedByPredictiveBack = { false },
        resolveStopsPx = { stops },
        availableHeightPx = { available },
        onApplyHeightPx = { height = it },
        onDragDismiss = { requests++ },
    )
    card.syncGrabber(
        state.grabberVisible, android.graphics.Color.BLACK, false,
        state.handleInsetPx(106f, available, density),
    )
    fun exact(size: Int) = View.MeasureSpec.makeMeasureSpec(size, View.MeasureSpec.EXACTLY)
    val navigation = px(24)
    card.setPadding(0, 0, 0, navigation)
    card.measure(exact(px(390)), exact(height + navigation))
    card.layout(0, 0, px(390), height + navigation)
    check(card.detentHeightPx() == stops.single())
    card.animateToSelectedDetent()
    check(!card.isAnimatingToHeight(height)) { "The navigation background changed the selected height" }
    check(!card.isImportantForAccessibility) { "The card exposes an unnamed action around the sheet" }
    check(card.content.top == px(28) && card.content.height == ceil(106f * density).toInt())
    val start = SystemClock.uptimeMillis()
    fun send(action: Int, ms: Long, y: Int) {
        val event = MotionEvent.obtain(start, start + ms, action, card.width / 2f, px(y).toFloat(), 0)
        try {
            check(card.dispatchTouchEvent(event))
        } finally {
            event.recycle()
        }
    }
    send(MotionEvent.ACTION_DOWN, 0, 80)
    send(MotionEvent.ACTION_UP, 10, 80)
    check(requests == 0)
    send(MotionEvent.ACTION_DOWN, 20, 10)
    send(MotionEvent.ACTION_MOVE, 40, 50)
    check(abs(height - (stops.single() - px(40))) <= 1 && requests == 0)
    send(MotionEvent.ACTION_MOVE, 80, 100)
    send(MotionEvent.ACTION_UP, 100, 100)
    check(requests == 1)
}
