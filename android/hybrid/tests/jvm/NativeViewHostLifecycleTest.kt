package exact.android

import android.content.Context
import android.graphics.Canvas
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeProvider
import android.widget.FrameLayout
import exact.android.NativeViewHostTest.addNode
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.charset.StandardCharsets
import java.util.Random

/**
 * End-to-end JVM lifecycle, compositing, touch-handoff, accessibility, scaling, and P13 fail-loud
 * tests exercising real [ExactNativeViewHost], [ExactNativeContainer], [SharedNativeModuleState],
 * and [CanvasAccessibility] instances against the lightweight JVM framework shims.
 */
internal object NativeViewHostLifecycleTest {
    internal fun requireTrue(cond: Boolean, msg: () -> String) {
        if (!cond) throw AssertionError(msg())
    }

    internal fun requireEquals(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    internal fun SceneNode.setUniformRadius(r: Float) {
        radiusTL = r
        radiusTR = r
        radiusBR = r
        radiusBL = r
    }

    internal fun SceneNode.setBounds(x: Float, y: Float, w: Float, h: Float) {
        this.x = x
        this.y = y
        this.width = w
        this.height = h
    }

    private fun SceneNode.setUniformBorder(w: Float, color: Int) {
        borderTop = w
        borderRight = w
        borderBottom = w
        borderLeft = w
        borderColorTop = color
        borderColorRight = color
        borderColorBottom = color
        borderColorLeft = color
    }

    internal fun encodeExnvTail(
        whole: Boolean,
        removals: IntArray = IntArray(0),
        upserts: List<Triple<Int, String, String>> = emptyList(),
    ): ByteBuffer {
        val buf = ByteBuffer.allocate(2048).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(NATIVE_VIEW_TAIL_MAGIC)
        buf.put(if (whole) 1 else 0)
        buf.putInt(removals.size)
        for (r in removals) buf.putInt(r)
        buf.putInt(upserts.size)
        for ((id, tag, props) in upserts) {
            buf.putInt(id)
            val tb = tag.toByteArray(StandardCharsets.UTF_8)
            buf.putInt(tb.size).put(tb)
            val pb = props.toByteArray(StandardCharsets.UTF_8)
            buf.putInt(pb.size).put(pb)
        }
        buf.flip()
        return buf
    }

    /** An `EXNC` block of one view, as `native_views.rs` writes it, before [tail]. */
    private fun coloured(id: Int, flags: Int, argb: Int, tail: ByteBuffer? = null): ByteBuffer {
        val buf = ByteBuffer.allocate(2048).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(0x45584E43).putInt(1).putInt(id).put(flags.toByte()).putInt(argb)
        tail?.let(buf::put)
        buf.flip()
        return buf
    }

    internal fun syncModuleContext(ctx: Context): ExactModuleContext = ExactModuleContext(
        androidContext = ctx,
        postDelayedHook = { _, _ -> },
        removeCallbacksHook = {},
        scheduleFrameHook = {},
        cancelFrameHook = {},
        postMainHook = { it() },
    )

    internal class RecordingChildView(
        context: Context,
        private val markerColor: Int = 0xFF123456.toInt(),
    ) : ViewGroup(context) {
        val touchLog = ArrayList<Int>()
        var consumeDown = true
        var drawCalls = 0
        var customBypassProvider: AccessibilityNodeProvider? = null

        override fun onDraw(canvas: Canvas) {
            drawCalls++
            val p = android.graphics.Paint().apply { color = markerColor }
            canvas.drawRect(-1f, -1f, -1f, -1f, p)
        }

        override fun dispatchTouchEvent(ev: MotionEvent): Boolean {
            touchLog.add(ev.actionMasked)
            return if (ev.actionMasked == MotionEvent.ACTION_DOWN) consumeDown else consumeDown
        }

        override fun getAccessibilityNodeProvider(): AccessibilityNodeProvider? {
            return customBypassProvider ?: super.getAccessibilityNodeProvider()
        }
    }

    internal class TestNativeModule(
        context: ExactModuleContext,
        private val onCreateView: (Map<String, String>, ExactNativeEvents) -> RecordingChildView,
    ) : ExactModule(context) {
        var createCount = 0
        var setPropsCount = 0
        var destroyCount = 0
        var moduleDestroyed = false
        var failNextCreate = false
        var failNextSetProps = false
        var failNextSetColors = false
        val instances = LinkedHashMap<Int, TestInstance>()
        var lastEvents: ExactNativeEvents? = null

        inner class TestInstance(
            val id: Int,
            override val view: RecordingChildView,
            events: ExactNativeEvents,
        ) : ExactNativeInstance(events) {
            var lastProps: Map<String, String> = emptyMap()
            val colours = ArrayList<Pair<Boolean, Int?>>()

            override fun setColors(dark: Boolean, accent: Int?) {
                if (failNextSetColors) {
                    failNextSetColors = false
                    throw IllegalStateException("injected setColors failure")
                }
                colours += dark to accent
            }

            override fun setProps(props: Map<String, String>) {
                if (failNextSetProps) {
                    failNextSetProps = false
                    throw IllegalStateException("injected setProps failure")
                }
                setPropsCount++
                lastProps = props
            }

            override fun destroy() {
                destroyCount++
            }
        }

        override val views = mapOf(
            "test-box" to ExactNativeFactory.of<TestNativeModule> { mod, props, events ->
                if (mod.failNextCreate) {
                    mod.failNextCreate = false
                    throw IllegalStateException("injected create failure")
                }
                mod.createCount++
                mod.lastEvents = events
                val v = mod.onCreateView(props, events)
                val inst = mod.TestInstance(mod.createCount, v, events)
                inst.lastProps = props
                mod.instances[mod.createCount] = inst
                inst
            },
        )

        override fun destroy() {
            moduleDestroyed = true
        }
    }

    fun runAll() {
        testPublishSceneLifecycleEagerMountRollbackAndSheetHost()
        testSheetColours()
        testContainerDispatchDrawEarlierSiblingBackdropCutoutsAndBorders()
        testTransparentNativeOverEarlierUnderlaysAndTranslucentSiblingGroups()
        testContainerTouchHandoffClipAndBlocking()
        NativeHandoffTest.runAll()
        NativeStretchTest.runAll()
        NativeHoleTest.runAll()
        testToggleState()
        testToggleLabels()
        testElementActions()
        testAccessSets()
        testSpinbutton()
        testButtonValue()
        testDisabledDynamicDescendantAndBypassProviderAccessibility()
        testOrdinaryDisabledHideCleanupInertAndFastExitAccessibility()
        testSvgAccessibleName()
        testCanvasAccessibilityVisibleIndexAndHoverOverflowAndLiftedReorder()
        NativeOcclusionTest.testZeroHeightWrapperOcclusionScaleZeroAndPlainAppParity()
        testNamedGroupIsOneStopWhileItsContentsAreSilent()
        testElementNamedByItsContentsIsOneStop()
        testFocusReturnsToTheUncoveredPage()
        testFadingParent500SiblingsLinearBackdropScalingAndFailLoudApi()
        NativeOcclusionTest.testNestedOpacityPixelBlendingRoundedAxOcclusionViewportClipAndOverflowCull()
    }

    private fun testPublishSceneLifecycleEagerMountRollbackAndSheetHost() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val am = ctx.getAccessibilityManagerForTest()
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(400, 800) }
        rootLayout.addView(canvasView)
        val scene = SceneState()
        val motion = View.OnGenericMotionListener { _, _ -> false }
        canvasView.setOnGenericMotionListener(motion)
        val emitted = ArrayList<String>()
        var moduleRef: TestNativeModule? = null

        val host = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = rootLayout,
            scene = scene,
            canvasView = canvasView,
            onNativeEvent = { _, id, _, kind, value -> emitted.add("$id:$kind:$value") },
            moduleFactory = { mc ->
                TestNativeModule(mc) { _, _ -> RecordingChildView(ctx) }.also { moduleRef = it }
            },
            moduleContext = syncModuleContext(ctx),
        )
        requireEquals(1, am.listenerCountForTest(), "init registers AccessibilityStateChangeListener")
        requireEquals(motion, canvasView.getOnGenericMotionListenerForTest(), "init keeps the canvas motion listener")

        // Publish scene with visible native view (2) and offscreen hidden native view (3, clipped by scroll).
        val err1 = host.publishScene(
            rev = 1L,
            whole = true,
            onCanvasUpdated = {
                scene.revision = 1L
                val root = addNode(scene, 1, w = 200f, h = 200f, flags = FLAG_SCROLLS, children = intArrayOf(2, 3))
                root.contentHeight = 1000f
                addNode(scene, 2, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 80f)
                addNode(scene, 3, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 500f, w = 100f, h = 80f)
                scene.roots = intArrayOf(1)
                scene.nativeViewIds = hashSetOf(2, 3)
                scene.nativeViewLayoutSeq++
                scene.nativeViewTopologySeq++
                host.applyTail(
                    coloured(2, 1, 0, encodeExnvTail(
                        whole = true,
                        upserts = listOf(
                            Triple(2, "test-box", "{\"n\":\"vis\"}"),
                            Triple(3, "test-box", "{\"n\":\"off\"}"),
                        ),
                    )),
                    deltaWhole = true,
                )
            },
            onSyncDialogs = {},
        )
        requireEquals(null, err1, "valid publishScene succeeds")
        val mod = requireNotNull(moduleRef)
        requireEquals(2, mod.createCount, "visible and hidden native views eagerly created before ack")
        requireEquals(1, canvasView.hardwareLayerAcquireCount, "hardware layer acquired when visible native view mounts")
        requireEquals(3, rootLayout.childCount, "2 containers + canvasView in rootLayout")
        requireEquals(2, rootLayout.indexOfChild(canvasView), "native viewports mount behind the canvas")
        val containers = List(2) { (rootLayout.getChildAt(it) as NativeViewport).container }
        val offContainer = containers.single { it.visibility == View.GONE }
        val visContainer = containers.single { it !== offContainer }
        requireEquals(View.VISIBLE, visContainer.visibility, "visible container is VISIBLE")
        requireEquals(
            View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS,
            offContainer.importantForAccessibility,
            "offscreen Step 3 container hides descendants from accessibility",
        )
        requireEquals(false, offContainer.interceptHoverForDisabledProxy, "hidden container does not intercept proxy hover")

        val coloured = mod.instances.values.single { it.lastProps["n"] == "vis" }
        requireEquals(listOf<Pair<Boolean, Int?>>(true to null), coloured.colours, "a new view gets its colours")
        repeat(2) {
            host.applyTail(coloured(2, 2, 0xFF336699.toInt()), deltaWhole = false)
            host.sync(failClosed = true)
        }
        requireEquals(
            listOf(true to null, false to 0xFF336699.toInt()), coloured.colours, "a view gets each change of its colours once",
        )
        requireEquals(2, mod.createCount, "new colours mount nothing")
        requireEquals(0, mod.setPropsCount, "new colours are no props")

        mod.failNextSetProps = true
        val err2 = host.publishScene(
            rev = 2L,
            whole = false,
            onCanvasUpdated = {
                scene.revision = 2L
                host.applyTail(
                    encodeExnvTail(whole = false, upserts = listOf(Triple(2, "test-box", "{\"n\":\"boom\"}"))),
                    deltaWhole = false,
                )
            },
            onSyncDialogs = {},
        )
        requireTrue(err2 != null) { "throwing setProps fails publishScene closed" }
        requireEquals(2, mod.destroyCount, "failed publishScene resets scene and destroys live instances")
        requireEquals(1, rootLayout.childCount, "reset removes native containers from rootLayout")
        requireEquals(0, canvasView.hardwareLayerAcquireCount, "hardware layer released after reset")

        val sheetCard = FrameLayout(ctx)
        val sheetCanvas = ExactCanvasView(ctx).apply {
            setSizeForTest(300, 300)
            renderRootOverride = 10
        }
        sheetCard.addView(sheetCanvas)
        val sheetHost = host.createSheetHost(sheetCard, sheetCanvas)
        requireEquals(2, am.listenerCountForTest(), "sheet host registers its own accessibility listener")
        sheetHost.onDestroy()
        requireEquals(1, am.listenerCountForTest(), "sheet host destroy unregisters its accessibility listener")
        requireEquals(false, mod.moduleDestroyed, "sheet host destroy does not destroy shared module")

        host.onDestroy()
        requireEquals(0, am.listenerCountForTest(), "main host destroy unregisters accessibility listener")
        requireEquals(motion, canvasView.getOnGenericMotionListenerForTest(), "destroy keeps the canvas motion listener")
        requireEquals(true, mod.moduleDestroyed, "main host destroy destroys owned module")
    }

    /** A view in a sheet follows its colours, and one that throws on them stops the publication. */
    private fun testSheetColours() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val scene = SceneState()
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(10))
        addNode(scene, 10, parentId = 1, w = 200f, h = 200f, flags = FLAG_DIALOG_ROOT, children = intArrayOf(11))
        addNode(scene, 11, parentId = 10, kind = KIND_NATIVE_VIEW, w = 100f, h = 80f)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(11)
        fun canvas() = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }
        val page = canvas()
        lateinit var mod: TestNativeModule
        val host = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = FrameLayout(ctx).apply { addView(page) },
            scene = scene,
            canvasView = page,
            onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = { mc -> TestNativeModule(mc) { _, _ -> RecordingChildView(ctx) }.also { mod = it } },
            moduleContext = syncModuleContext(ctx),
        )
        val sheet = canvas().apply { renderRootOverride = 10 }
        val sheetHost = host.createSheetHost(FrameLayout(ctx).apply { addView(sheet) }, sheet)
        fun publish(tail: ByteBuffer, whole: Boolean = false) = host.publishScene(
            rev = 1L, whole = whole, onCanvasUpdated = { host.applyTail(tail, whole) },
            onSyncDialogs = { sheetHost.sync(failClosed = true) },
        )
        val views = encodeExnvTail(whole = true, upserts = listOf(Triple(11, "test-box", "{}")))
        requireEquals(null, publish(coloured(11, 1, 0, views), whole = true), "a sheet opens")
        val view = mod.instances.values.single()
        requireEquals(null, publish(coloured(11, 2, 0xFF336699.toInt())), "the colours change")
        requireEquals(listOf(true to null, false to 0xFF336699.toInt()), view.colours, "a view in a sheet gets its colours")

        mod.failNextSetColors = true
        requireTrue(publish(coloured(11, 1, 0)) != null) { "a view that throws on its colours fails the publication" }
        requireEquals(2, view.colours.size, "the failed colours are not recorded")
        sheetHost.onDestroy()
        host.onDestroy()
    }

    private fun testContainerDispatchDrawEarlierSiblingBackdropCutoutsAndBorders() {
        val ctx = Context()
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(400, 400) }
        rootLayout.addView(canvasView)
        val scene = SceneState()
        val childViews = ArrayList<RecordingChildView>()

        val host = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = rootLayout,
            scene = scene,
            canvasView = canvasView,
            onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = { mc ->
                TestNativeModule(mc) { _, _ -> RecordingChildView(ctx).also { childViews.add(it) } }
            },
            moduleContext = syncModuleContext(ctx),
        )

        // Case A: White root (1) -> [Red earlier Contract sibling (2) at 0..60, Transparent native view (3) at 0..100].
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 3)).bgColor = 0xFFFFFFFF.toInt()
        addNode(scene, 2, parentId = 1, x = 0f, y = 0f, w = 60f, h = 100f).bgColor = 0xFFFF0000.toInt()
        addNode(scene, 3, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(3)
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        host.applyTail(encodeExnvTail(true, upserts = listOf(Triple(3, "test-box", "{}"))), deltaWhole = true)
        host.sync(failClosed = true)

        val cA = (rootLayout.getChildAt(0) as NativeViewport).container
        val canvasA = Canvas()
        cA.draw(canvasA)
        val whiteIdx = canvasA.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFFFFFFFF.toInt() }
        val redIdx = canvasA.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFFFF0000.toInt() && it.r == 120f }
        val childIdx = canvasA.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFF123456.toInt() }
        requireTrue(whiteIdx >= 0 && redIdx > whiteIdx && childIdx > redIdx) {
            "Case A draws WHITE -> RED earlier sibling [0..120px] -> transparent child view: ${canvasA.ops}"
        }

        // Case B: White root (1) -> 50% group (2) -> [opaque BLUE native view (3) with 2dp GREEN border,
        // deep depth-5 wrapper chain (4->5->6->7->8) with clipped rounded opaque RED later sibling (8)].
        host.resetAll()
        scene.nodes.clear()
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2)).bgColor = 0xFFFFFFFF.toInt()
        addNode(scene, 2, parentId = 1, w = 200f, h = 200f, opacity = 0.5f, children = intArrayOf(3, 4))
        val nvB = addNode(scene, 3, parentId = 2, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        nvB.bgColor = 0xFF0000FF.toInt()
        nvB.setUniformBorder(2f, 0xFF00FF00.toInt())
        val clipWrap = addNode(scene, 4, parentId = 2, x = 0f, y = 0f, w = 100f, h = 100f, children = intArrayOf(5))
        clipWrap.clipEnabled = true
        clipWrap.clipX = 50f
        clipWrap.clipY = 0f
        clipWrap.clipW = 50f
        clipWrap.clipH = 100f
        addNode(scene, 5, parentId = 4, w = 100f, h = 100f, children = intArrayOf(6))
        addNode(scene, 6, parentId = 5, w = 100f, h = 100f, children = intArrayOf(7))
        addNode(scene, 7, parentId = 6, w = 100f, h = 100f, children = intArrayOf(8))
        val deepSib = addNode(scene, 8, parentId = 7, x = 40f, y = 0f, w = 60f, h = 100f)
        deepSib.bgColor = 0xFFFF0000.toInt()
        deepSib.setUniformRadius(10f)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(3)
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        host.applyTail(encodeExnvTail(true, upserts = listOf(Triple(3, "test-box", "{}"))), deltaWhole = true)
        host.sync(failClosed = true)

        val cB = (rootLayout.getChildAt(0) as NativeViewport).container
        val canvasB = Canvas()
        cB.draw(canvasB)
        val saveLayerIdx = canvasB.ops.indexOfFirst { it.op == "saveLayerAlpha" && it.alpha in 127..128 }
        val blueIdx = canvasB.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFF0000FF.toInt() }
        val borderIdx = canvasB.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFF00FF00.toInt() && it.isStroke }
        val clipIdx = canvasB.ops.indexOfFirst { it.op == "clipRect" && it.l == 100f && it.r == 200f }
        val clearIdx = canvasB.ops.indexOfFirst { it.isClear && it.color == 0xFF000000.toInt() }
        val restoreIdx = canvasB.ops.indexOfLast { it.op == "restore" }
        requireTrue(
            saveLayerIdx >= 0 &&
                blueIdx > saveLayerIdx &&
                borderIdx > blueIdx &&
                clipIdx > borderIdx &&
                clearIdx > clipIdx &&
                restoreIdx > clearIdx,
        ) {
            "Case B draws saveLayerAlpha(128) -> BLUE -> GREEN stroke border -> clipRect -> opaque CLEAR cutout -> restore: ${canvasB.ops}"
        }
        host.onDestroy()
    }

    private fun testContainerTouchHandoffClipAndBlocking() {
        val ctx = Context()
        val container = ExactNativeContainer(ctx).apply {
            setSizeForTest(200, 200)
            handoff = NativeHandoffTest.vertical(ctx)
        }
        val child = RecordingChildView(ctx)
        container.addView(child)

        // 1. Out-of-clip touch never reaches child.
        container.touchClipRect = android.graphics.Rect(0, 0, 100, 100)
        val outDown = MotionEvent.obtain(10L, 10L, MotionEvent.ACTION_DOWN, 150f, 50f, 0)
        requireEquals(false, container.dispatchTouchEvent(outDown), "out-of-clip touch rejected")
        requireEquals(0, child.touchLog.size, "out-of-clip touch never reaches child")
        container.touchClipRect = null

        // 2. When canvas rejects synthetic ACTION_DOWN during drag, child is NOT cancelled.
        val order1 = ArrayList<String>()
        container.forwardTouchToCanvas = { ev ->
            order1.add("canvas:${ev.actionMasked}")
            false
        }
        val d1 = MotionEvent.obtain(20L, 20L, MotionEvent.ACTION_DOWN, 50f, 50f, 0)
        requireEquals(true, container.dispatchTouchEvent(d1), "child consumes down")
        val m1 = MotionEvent.obtain(20L, 30L, MotionEvent.ACTION_MOVE, 50f, 100f, 0)
        requireEquals(true, container.dispatchTouchEvent(m1), "rejected handoff keeps move on child")
        requireEquals(listOf("canvas:0"), order1, "rejected handoff tried synthetic ACTION_DOWN on canvas")
        requireTrue(!child.touchLog.contains(MotionEvent.ACTION_CANCEL)) {
            "rejected synthetic ACTION_DOWN must NOT cancel child touch stream"
        }
        val u1 = MotionEvent.obtain(20L, 40L, MotionEvent.ACTION_UP, 50f, 100f, 0)
        container.dispatchTouchEvent(u1)

        // 3. When canvas accepts synthetic ACTION_DOWN, canvas receives DOWN BEFORE child receives CANCEL.
        child.touchLog.clear()
        val order2 = ArrayList<String>()
        container.forwardTouchToCanvas = { ev ->
            order2.add("canvas:${ev.actionMasked}")
            true
        }
        val childWithOrder = object : View(ctx) {
            override fun onTouchEvent(ev: MotionEvent): Boolean {
                order2.add("child:${ev.actionMasked}")
                return true
            }
        }
        container.removeAllViews()
        container.addView(childWithOrder)
        val d2 = MotionEvent.obtain(50L, 50L, MotionEvent.ACTION_DOWN, 50f, 50f, 0)
        requireEquals(true, container.dispatchTouchEvent(d2), "down accepted by child")
        val m2 = MotionEvent.obtain(50L, 60L, MotionEvent.ACTION_MOVE, 50f, 100f, 0)
        requireEquals(true, container.dispatchTouchEvent(m2), "accepted handoff moves to canvas")
        requireEquals(
            listOf("child:0", "canvas:0", "child:3", "canvas:2"),
            order2,
            "handoff sends synthetic ACTION_DOWN to canvas BEFORE cancelling child, then forwards MOVE",
        )
        val u2 = MotionEvent.obtain(50L, 70L, MotionEvent.ACTION_UP, 50f, 100f, 0)
        requireEquals(true, container.dispatchTouchEvent(u2), "handed-off ACTION_UP routes to canvas")
        requireEquals("canvas:1", order2.last(), "ACTION_UP delivered to canvas")

        order2.clear()
        for (action in listOf(MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_MOVE, MotionEvent.ACTION_UP)) {
            val y = if (action == MotionEvent.ACTION_MOVE) 100f else 50f
            val event = MotionEvent.obtain(80L, 90L, action, 50f, y, 0)
            container.dispatchTouchEvent(event)
            event.recycle()
        }
        requireEquals(listOf("child:0", "child:5", "child:2", "child:1"), order2, "a second pointer leaves the contact with the child")
    }

    private fun testDisabledDynamicDescendantAndBypassProviderAccessibility() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val am = ctx.getAccessibilityManagerForTest()
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(400, 400) }
        rootLayout.addView(canvasView)
        val scene = SceneState()
        var mountedGroup: RecordingChildView? = null

        val host = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = rootLayout,
            scene = scene,
            canvasView = canvasView,
            onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = { mc ->
                TestNativeModule(mc) { _, _ -> RecordingChildView(ctx).also { mountedGroup = it } }
            },
            moduleContext = syncModuleContext(ctx),
        )

        // Mount disabled native ViewGroup with a custom AccessibilityNodeProvider that bypasses delegate.
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2))
        val nv = addNode(scene, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 80f, flags = FLAG_DISABLED)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(2)
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        host.applyTail(encodeExnvTail(true, upserts = listOf(Triple(2, "test-box", "{}"))), deltaWhole = true)
        host.sync(failClosed = true)

        val container = (rootLayout.getChildAt(0) as NativeViewport).container
        val group = requireNotNull(mountedGroup)
        val bypassProvider = object : AccessibilityNodeProvider() {}
        group.customBypassProvider = bypassProvider

        // Accessibility OFF: bypass provider is NOT disabled and no ViewTreeObserver listener attached.
        requireEquals(true, group.isEnabled, "bypass view remains enabled while accessibility is OFF")
        requireEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO, container.importantForAccessibility, "container is NO while ax OFF")
        requireEquals(0, container.viewTreeObserver.listenerCountForTest(), "no global layout listener while ax OFF")

        // Turn accessibility ON: bypass provider disabled + proxy activated + global layout listener attached.
        am.setEnabledForTest(true)
        requireEquals(false, group.isEnabled, "bypass provider disabled when accessibility turns ON")
        requireEquals(View.IMPORTANT_FOR_ACCESSIBILITY_YES, container.importantForAccessibility, "container proxy activated")
        requireEquals(true, container.interceptHoverForDisabledProxy, "proxy hover interception enabled")
        requireEquals(1, container.viewTreeObserver.listenerCountForTest(), "disabled global layout listener attached")

        // Async clickable child added without a scene delta: addChildrenForAccessibility reconciles it!
        group.customBypassProvider = null
        am.setEnabledForTest(true)
        requireEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO, container.importantForAccessibility, "proxy deactivated when no bypass")
        val asyncChild1 = View(ctx).apply { isClickable = true }
        group.addView(asyncChild1)
        container.addChildrenForAccessibility(ArrayList())
        requireTrue(asyncChild1.accessibilityDelegate != null) { "addChildrenForAccessibility wraps newly added descendant" }
        requireEquals(false, asyncChild1.createAccessibilityNodeInfo().isEnabled, "new descendant reports disabled")
        requireEquals(
            false,
            asyncChild1.performAccessibilityAction(AccessibilityNodeInfo.ACTION_CLICK, null),
            "ACTION_CLICK refused on dynamically added disabled descendant",
        )

        // Second async clickable child reconciled via OnGlobalLayoutListener!
        val asyncChild2 = View(ctx).apply { isClickable = true }
        group.addView(asyncChild2)
        container.viewTreeObserver.dispatchOnGlobalLayout()
        requireEquals(
            false,
            asyncChild2.performAccessibilityAction(AccessibilityNodeInfo.ACTION_CLICK, null),
            "ACTION_CLICK refused on descendant reconciled via OnGlobalLayoutListener",
        )

        // Hide binding (covered) with bypass provider active -> proxy torn down, NO_HIDE_DESCENDANTS kept across prop update.
        group.customBypassProvider = bypassProvider
        am.setEnabledForTest(true)
        requireEquals(true, container.interceptHoverForDisabledProxy, "proxy re-activated before hide")
        nv.flags = FLAG_DISABLED or FLAG_COVERED
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        host.applyTail(encodeExnvTail(false, upserts = listOf(Triple(2, "test-box", "{\"v\":\"2\"}"))), deltaWhole = false)
        host.sync(failClosed = true)
        requireEquals(View.GONE, container.visibility, "covered binding hidden")
        requireEquals(
            View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS,
            container.importantForAccessibility,
            "hidden binding keeps NO_HIDE_DESCENDANTS after Step 3 prop update",
        )
        requireEquals(false, container.interceptHoverForDisabledProxy, "hidden binding disables proxy hover")
        requireEquals(true, group.isEnabled, "hidden binding restores bypassed view enabled state")
        requireEquals(0, container.viewTreeObserver.listenerCountForTest(), "hidden binding detaches layout listener")

        host.onDestroy()
    }

    private fun testCanvasAccessibilityVisibleIndexAndHoverOverflowAndLiftedReorder() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val am = ctx.getAccessibilityManagerForTest()
        am.setEnabledForTest(true)
        am.setTouchExplorationEnabledForTest(true)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }
        val scene = SceneState().apply { trackNativeViews = true }
        val gestures = GestureController()

        // Zero-height non-clipping wrapper (3) with overflowing pressable button (4) over native view (2).
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 3))
        addNode(scene, 2, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        addNode(scene, 3, parentId = 1, x = 0f, y = 0f, w = 100f, h = 0f, children = intArrayOf(4))
        val btn = addNode(scene, 4, parentId = 3, kind = KIND_BUTTON, x = 0f, y = 0f, w = 50f, h = 40f, flags = FLAG_PRESSABLE)
        btn.label = "OverflowAction"
        scene.roots = intArrayOf(1)

        val ax = CanvasAccessibility(
            view = canvasView,
            scene = scene,
            gestures = gestures,
            onPress = { _, _, _ -> },
            onScrollAction = { _, _ -> },
        )
        val exposed = ax.exposedVirtualIds()
        requireTrue(4 in exposed) { "collectAx exposes overflowing button inside zero-height wrapper: $exposed" }
        requireEquals(4, ax.getVirtualViewAt(25f, 20f), "getVirtualViewAt resolves exposed overflowing button")

        val hoverBtn = MotionEvent.obtain(10L, 10L, MotionEvent.ACTION_HOVER_ENTER, 25f, 20f, 0)
        hoverBtn.setSource(InputDevice.SOURCE_TOUCHSCREEN)
        requireEquals(true, ax.dispatchHoverEvent(hoverBtn), "dispatchHoverEvent claims overflowing button")
        requireEquals(false, ax.lastHoverWasNativePassthrough, "overflowing button does not pass through")

        val hoverNv = MotionEvent.obtain(10L, 20L, MotionEvent.ACTION_HOVER_MOVE, 25f, 70f, 0)
        hoverNv.setSource(InputDevice.SOURCE_TOUCHSCREEN)
        requireEquals(false, ax.dispatchHoverEvent(hoverNv), "uncovered native region returns false from canvas hover")
        requireEquals(true, ax.lastHoverWasNativePassthrough, "uncovered native region sets passthrough flag")

        // Lifted reorder row (5) covers button (6) until hiddenReorderRowId == 5.
        val s2 = SceneState().apply { trackNativeViews = true }
        val g2 = GestureController()
        addNode(s2, 1, w = 200f, h = 200f, children = intArrayOf(6, 5))
        val underBtn = addNode(s2, 6, parentId = 1, kind = KIND_BUTTON, x = 0f, y = 0f, w = 100f, h = 50f, flags = FLAG_PRESSABLE)
        underBtn.label = "Under"
        addNode(s2, 5, parentId = 1, x = 0f, y = 0f, w = 100f, h = 50f).bgColor = 0xFF000000.toInt()
        s2.roots = intArrayOf(1)
        val ax2 = CanvasAccessibility(canvasView, s2, g2, { _, _, _ -> }, { _, _ -> })
        requireTrue(6 !in ax2.exposedVirtualIds()) { "non-lifted opaque row covers underlying button" }
        requireEquals(0, hitTestScene(s2, 0, { null }, 50f, 25f, hiddenReorderRowId = 0).pressableId, "non-lifted row blocks pointer")

        g2.hiddenReorderRowId = 5
        ax2.markGeometryStale()
        requireTrue(6 in ax2.exposedVirtualIds()) { "lifted reorder row un-occludes underlying button in collectAx" }
        requireEquals(6, hitTestScene(s2, 0, { null }, 50f, 25f, hiddenReorderRowId = 5).pressableId, "lifted row unblocks pointer")
    }

    private fun testFadingParent500SiblingsLinearBackdropScalingAndFailLoudApi() {
        // 1. 500 disjoint children (250 native views + 250 opaque Contract boxes) under a 50%-opacity parent.
        val scene = SceneState()
        val count = 500
        val childIds = IntArray(count) { it + 2 }
        addNode(scene, 1, w = 400f, h = count * 40f, opacity = 0.5f, children = childIds)
        for (i in 0 until count) {
            val id = i + 2
            val isNv = (i and 1) == 0
            val n = addNode(
                scene,
                id,
                parentId = 1,
                kind = if (isNv) KIND_NATIVE_VIEW else KIND_BOX,
                x = 0f,
                y = i * 40f,
                w = 300f,
                h = 36f,
            )
            n.bgColor = if (isNv) 0xFF0000FF.toInt() else 0xFFFF0000.toInt()
        }
        scene.roots = intArrayOf(1)

        val cache = OcclusionSyncCache()
        for (i in 0 until count step 2) {
            val plan = resolveNativeBackdropPlan(scene, i + 2, cache = cache)
            requireEquals(0.5f, plan.containerAlpha, "disjoint fading native view folds 0.5 alpha")
            requireEquals(0, plan.layers.size, "disjoint fading native view needs zero extra layers")
        }
        requireEquals(
            0,
            cache.lastBackdropCandidateVisits,
            "500 vertical disjoint siblings under fading parent visit zero non-overlapping candidates",
        )
        requireTrue(cache.lastBackdropCandidateAttempts <= count * 6) {
            "500 vertical disjoint siblings stay O(N) attempted candidates (quadratic would exceed 60,000), got ${cache.lastBackdropCandidateAttempts}"
        }

        // 1b. 500 disjoint HORIZONTAL siblings at identical Y under a 50%-opacity parent (2D spatial grid).
        val hScene = SceneState()
        val hIds = IntArray(count) { it + 2 }
        addNode(hScene, 1, w = count * 40f, h = 100f, opacity = 0.5f, children = hIds)
        for (i in 0 until count) {
            val id = i + 2
            val isNv = (i and 1) == 0
            val n = addNode(
                hScene,
                id,
                parentId = 1,
                kind = if (isNv) KIND_NATIVE_VIEW else KIND_BOX,
                x = i * 40f,
                y = 0f,
                w = 36f,
                h = 80f,
            )
            n.bgColor = if (isNv) 0xFF0000FF.toInt() else 0xFFFF0000.toInt()
        }
        hScene.roots = intArrayOf(1)
        val hCache = OcclusionSyncCache()
        val occVisits = IntArray(1)
        for (i in 0 until count step 2) {
            val id = i + 2
            val x = i * 40f
            requireEquals(
                false,
                hScene.coveredByLaterSibling(
                    id, x, 0f, x + 36f, 80f,
                    strictOpaqueUnrounded = true,
                    requirePointerOpaque = true,
                    cache = hCache,
                    visitCounter = occVisits,
                ),
                "horizontal disjoint sibling not occluded",
            )
            val plan = resolveNativeBackdropPlan(hScene, id, cache = hCache)
            requireEquals(0.5f, plan.containerAlpha, "horizontal disjoint fading native view folds 0.5 alpha")
            requireEquals(0, plan.layers.size, "horizontal disjoint fading native view needs zero extra layers")
        }
        requireEquals(0, hCache.lastBackdropCandidateVisits, "horizontal disjoint siblings visit zero overlapping candidates")
        requireTrue(hCache.lastBackdropCandidateAttempts <= count * 6) {
            "500 horizontal disjoint siblings stay O(N) attempted candidates in 2D grid (quadratic would exceed 60,000), got ${hCache.lastBackdropCandidateAttempts}"
        }
        requireTrue(occVisits[0] <= count * 6) {
            "500 horizontal disjoint siblings stay O(N) in regular 2D occlusion pass (quadratic would exceed 30,000), got ${occVisits[0]}"
        }

        // 2. Seeded differential parity: cached vs uncached resolveNativeBackdropPlan across overlapping
        // native views, videos, and translucent multi-child earlier-sibling groups.
        val rng = Random(0x5EED1024L)
        val sDiff = SceneState()
        val nSib = 36
        val sibIds = IntArray(nSib) { it + 2 }
        addNode(sDiff, 1, w = 300f, h = 600f, opacity = 0.5f, children = sibIds).bgColor = 0xFFFFFFFF.toInt()
        var nextChildId = 100
        for (i in 0 until nSib) {
            val id = i + 2
            val kind = when (i % 4) {
                0 -> KIND_NATIVE_VIEW
                1 -> KIND_VIDEO
                else -> KIND_BOX
            }
            val y = (rng.nextInt(20) * 20).toFloat()
            val h = (20 + rng.nextInt(80)).toFloat()
            val n = addNode(
                sDiff,
                id,
                parentId = 1,
                kind = kind,
                x = (rng.nextInt(5) * 20).toFloat(),
                y = y,
                w = 120f,
                h = h,
                opacity = if (rng.nextBoolean()) 1f else 0.7f,
            )
            n.bgColor = if (kind != KIND_BOX && rng.nextBoolean()) 0 else (0xFF000000.toInt() or rng.nextInt(0xFFFFFF))
            if (kind == KIND_BOX && n.opacity < 0.999f) {
                val c1 = nextChildId++
                val c2 = nextChildId++
                n.children = intArrayOf(c1, c2)
                addNode(sDiff, c1, parentId = id, x = 0f, y = 0f, w = 80f, h = 40f).bgColor = 0xFFFF0000.toInt()
                addNode(sDiff, c2, parentId = id, x = 10f, y = 5f, w = 80f, h = 40f).bgColor = 0xFF0000FF.toInt()
            }
        }
        sDiff.roots = intArrayOf(1)
        val diffCache = OcclusionSyncCache()
        for (i in 0 until nSib step 4) {
            val id = i + 2
            val uncached = resolveNativeBackdropPlan(sDiff, id, cache = null)
            val cached = resolveNativeBackdropPlan(sDiff, id, cache = diffCache)
            requireEquals(uncached.containerAlpha, cached.containerAlpha, "cached backdrop containerAlpha parity node=$id")
            requireEquals(uncached.contentAlpha, cached.contentAlpha, "cached backdrop contentAlpha parity node=$id")
            requireEquals(uncached.needsRootSaveLayer, cached.needsRootSaveLayer, "cached backdrop needsRootSaveLayer parity node=$id")
            requireEquals(uncached.layers.size, cached.layers.size, "cached backdrop layer count parity node=$id")
            for (k in uncached.layers.indices) {
                requireTrue(uncached.layers[k].sameAs(cached.layers[k])) {
                    "cached backdrop layer[$k] mismatch on node=$id"
                }
            }
        }

        // 3. P13 fail-loud checks on unsupported ExactNativeApi entry points.
        var firstFrameRejected = false
        try {
            ExactNativeFactory.of<TestNativeModule>(firstFrame = true) { _, _, _ -> throw AssertionError("unreachable") }
        } catch (_: IllegalArgumentException) {
            firstFrameRejected = true
        }
        requireTrue(firstFrameRejected) { "ExactNativeFactory(firstFrame = true) must fail loudly (P13)" }

        val ctx = Context()
        val mod = TestNativeModule(syncModuleContext(ctx)) { _, _ -> RecordingChildView(ctx) }
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }
        rootLayout.addView(canvasView)
        val sApi = SceneState()
        addNode(sApi, 1, w = 200f, h = 200f, children = intArrayOf(2))
        addNode(sApi, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 80f)
        sApi.roots = intArrayOf(1)
        sApi.nativeViewIds = hashSetOf(2)
        sApi.nativeViewLayoutSeq++
        sApi.nativeViewTopologySeq++
        val apiHost = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = rootLayout,
            scene = sApi,
            canvasView = canvasView,
            onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = { mod },
            moduleContext = syncModuleContext(ctx),
        )
        apiHost.applyTail(encodeExnvTail(true, upserts = listOf(Triple(2, "test-box", "{}"))), deltaWhole = true)
        apiHost.sync(failClosed = true)
        val sizes = mutableListOf<Triple<Float, Float, Float?>>()
        apiHost.shared.onIntrinsicSize = { rev, id, gen, w, h, baseline ->
            check(rev == sApi.revision && id == 2 && gen == sApi.nodes[2]?.generation)
            sizes.add(Triple(w, h, baseline))
        }
        val sink = requireNotNull(mod.lastEvents)
        sink.intrinsicSize(100f, 50f)
        sink.intrinsicSize(100f, 50f)
        sink.intrinsicSize(100f, 50f, 25.08f)
        sink.intrinsicSize(100f, 50f, 25.08f)
        sink.intrinsicSize(100f, 50f, 30.36f)
        sink.intrinsicSize(100f, 50f)
        for (edge in listOf(0f, 50f)) sink.intrinsicSize(100f, 50f, edge)
        requireTrue(runCatching { sink.intrinsicSize(Float.NaN, 50f) }.isFailure) { "invalid size" }
        for (outside in listOf(Float.NaN, Float.POSITIVE_INFINITY, -1f, 50.5f)) {
            requireTrue(runCatching { sink.intrinsicSize(100f, 50f, outside) }.isFailure) {
                "a baseline outside the view: $outside"
            }
        }
        apiHost.onDestroy()
        sink.intrinsicSize(20f, 20f)
        sink.intrinsicSize(100f, 50f, 12f)
        requireEquals(
            listOf(null, 25.08f, 30.36f, null, 0f, 50f).map { Triple(100f, 50f, it) },
            sizes,
            "report each new size or baseline once, and none from a retired mount",
        )
    }

    private fun testTransparentNativeOverEarlierUnderlaysAndTranslucentSiblingGroups() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(400, 400) }
        rootLayout.addView(canvasView)
        val scene = SceneState()
        val host = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = rootLayout,
            scene = scene,
            canvasView = canvasView,
            onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = { mc -> TestNativeModule(mc) { _, _ -> RecordingChildView(ctx, 0xFF123456.toInt()) } },
            moduleContext = syncModuleContext(ctx),
        )

        // Case 1: Transparent native view (3) overlapping earlier native view (2) on WHITE parent (1).
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2, 3)).bgColor = 0xFFFFFFFF.toInt()
        addNode(scene, 2, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        addNode(scene, 3, parentId = 1, kind = KIND_NATIVE_VIEW, x = 20f, y = 20f, w = 100f, h = 100f)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(2, 3)
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        host.applyTail(
            encodeExnvTail(true, upserts = listOf(Triple(2, "test-box", "{}"), Triple(3, "test-box", "{}"))),
            deltaWhole = true,
        )
        host.sync(failClosed = true)

        val upperContainer = (0 until rootLayout.childCount)
            .map { rootLayout.getChildAt(it) }
            .filterIsInstance<NativeViewport>()
            .last().container
        val c1 = Canvas()
        upperContainer.draw(c1)
        val rootLayerIdx = c1.ops.indexOfFirst { it.op == "saveLayer" }
        val whiteIdx = c1.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFFFFFFFF.toInt() }
        val clearIdx = c1.ops.indexOfFirst { it.isClear && it.l == -20f && it.t == -20f && it.r == 80f && it.b == 80f }
        val childIdx = c1.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFF123456.toInt() }
        val restoreIdx = c1.ops.indexOfLast { it.op == "restore" }
        requireTrue(rootLayerIdx >= 0 && whiteIdx > rootLayerIdx && clearIdx > whiteIdx && childIdx > clearIdx && restoreIdx > childIdx) {
            "Transparent native view over earlier native view must punch CLEAR cutout in WHITE backdrop: ${c1.ops}"
        }

        // Case 2: Earlier KIND_VIDEO (10) -> intermediate semi-transparent GREEN box (11) -> transparent native view (12).
        scene.nodes.clear()
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(10, 11, 12)).bgColor = 0xFFFFFFFF.toInt()
        addNode(scene, 10, parentId = 1, kind = KIND_VIDEO, x = 0f, y = 0f, w = 100f, h = 100f)
        addNode(scene, 11, parentId = 1, x = 10f, y = 10f, w = 80f, h = 80f).bgColor = 0x8000FF00.toInt()
        addNode(scene, 12, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(12)
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        host.applyTail(encodeExnvTail(true, upserts = listOf(Triple(12, "test-box", "{}"))), deltaWhole = true)
        host.sync(failClosed = true)

        val videoOverContainer = (0 until rootLayout.childCount)
            .map { rootLayout.getChildAt(it) }
            .filterIsInstance<NativeViewport>()
            .single().container
        val c2 = Canvas()
        videoOverContainer.draw(c2)
        val vRootIdx = c2.ops.indexOfFirst { it.op == "saveLayer" }
        val vWhiteIdx = c2.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFFFFFFFF.toInt() }
        val vClearIdx = c2.ops.indexOfFirst { it.isClear && it.l == 0f && it.r == 100f }
        val vGreenIdx = c2.ops.indexOfFirst { it.op == "drawRect" && it.color == 0x8000FF00.toInt() }
        val vChildIdx = c2.ops.indexOfFirst { it.op == "drawRect" && it.color == 0xFF123456.toInt() }
        requireTrue(vRootIdx >= 0 && vWhiteIdx > vRootIdx && vClearIdx > vWhiteIdx && vGreenIdx > vClearIdx && vChildIdx > vGreenIdx) {
            "Transparent native view over earlier video + intermediate green sibling draws in exact paint order: ${c2.ops}"
        }

        // Case 3: Earlier native view (22) and transparent native view (23) sharing translucent ancestor (21) under WHITE (20).
        val sShared = SceneState()
        addNode(sShared, 20, w = 200f, h = 200f, children = intArrayOf(21)).bgColor = 0xFFFFFFFF.toInt()
        addNode(sShared, 21, parentId = 20, w = 150f, h = 150f, opacity = 0.5f, children = intArrayOf(22, 23)).bgColor = 0xFFFFFF00.toInt()
        addNode(sShared, 22, parentId = 21, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        addNode(sShared, 23, parentId = 21, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        sShared.roots = intArrayOf(20)
        val sharedPlan = resolveNativeBackdropPlan(sShared, 23, cache = OcclusionSyncCache())
        requireEquals(true, sharedPlan.needsRootSaveLayer, "shared translucent ancestor underlay needs root saveLayer")
        val sharedCont = ExactNativeContainer(ctx).apply {
            setSizeForTest(100, 100)
            setBackdropLayers(sharedPlan.layers, 1f, sharedPlan.needsRootSaveLayer)
        }
        val c3 = Canvas()
        sharedCont.draw(c3)
        val sWhite = c3.ops.indexOfFirst { it.color == 0xFFFFFFFF.toInt() }
        val sClearOuter = c3.ops.indexOfFirst { it.isClear }
        val sGroup = c3.ops.indexOfFirst { it.op == "saveLayerAlpha" && it.alpha in 127..128 }
        val sYellow = c3.ops.indexOfFirst { it.color == 0xFFFFFF00.toInt() }
        val sClearInner = c3.ops.indexOfLast { it.isClear }
        requireTrue(sWhite >= 0 && sClearOuter > sWhite && sGroup > sClearOuter && sYellow > sGroup && sClearInner > sYellow) {
            "Shared translucent ancestor clears outer WHITE before group and inner YELLOW inside group: ${c3.ops}"
        }

        // Case 4: Earlier translucent sibling (31, opacity=0.5) with overlapping opaque RED (32) + BLUE (33).
        val sGrp = SceneState()
        addNode(sGrp, 30, w = 200f, h = 200f, children = intArrayOf(31, 34)).bgColor = 0xFFFFFFFF.toInt()
        addNode(sGrp, 31, parentId = 30, w = 100f, h = 100f, opacity = 0.5f, children = intArrayOf(32, 33))
        addNode(sGrp, 32, parentId = 31, w = 100f, h = 100f).bgColor = 0xFFFF0000.toInt()
        addNode(sGrp, 33, parentId = 31, w = 100f, h = 100f).bgColor = 0xFF0000FF.toInt()
        addNode(sGrp, 34, parentId = 30, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        sGrp.roots = intArrayOf(30)
        val grpPlan = resolveNativeBackdropPlan(sGrp, 34, cache = OcclusionSyncCache())
        val grpCont = ExactNativeContainer(ctx).apply {
            setSizeForTest(100, 100)
            setBackdropLayers(grpPlan.layers, 1f, grpPlan.needsRootSaveLayer)
            addView(RecordingChildView(ctx, 0xFF123456.toInt()))
        }
        val c4 = Canvas()
        grpCont.draw(c4)
        val gWhite = c4.ops.indexOfFirst { it.color == 0xFFFFFFFF.toInt() }
        val gOpen = c4.ops.indexOfFirst { it.op == "saveLayerAlpha" && it.alpha in 127..128 }
        val gRed = c4.ops.indexOfFirst { it.color == 0xFFFF0000.toInt() }
        val gBlue = c4.ops.indexOfFirst { it.color == 0xFF0000FF.toInt() }
        val gRestore = c4.ops.indexOfFirst { it.op == "restore" }
        val gChild = c4.ops.indexOfFirst { it.color == 0xFF123456.toInt() }
        requireTrue(gWhite >= 0 && gOpen > gWhite && gRed > gOpen && gBlue > gRed && gRestore > gBlue && gChild > gRestore) {
            "Earlier translucent sibling group isolates opaque RED + BLUE inside ONE saveLayerAlpha(128): ${c4.ops}"
        }

        // Case 5: Single-source-of-truth border parity between ExactNativeContainer and shared drawBoxBorders.
        val strokeP = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG)
        strokeP.style = android.graphics.Paint.Style.STROKE
        val fillP = android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG)
        val path = BoxPath()
        val ink = 0xFF112233.toInt()
        for (corners in listOf("square", "even", "uneven")) {
            val refCanvas = Canvas()
            val borderCont = ExactNativeContainer(ctx).apply { setSizeForTest(120, 80) }
            if (corners == "square") {
                borderCont.setBorder(2f, 4f, 6f, 8f, 0xFFFF0000.toInt(), 0xFF00FF00.toInt(), 0xFF0000FF.toInt(), 0xFFFFFF00.toInt())
                drawBoxBorders(refCanvas, 120f, 80f, 2f, 4f, 6f, 8f, 0xFFFF0000.toInt(), 0xFF00FF00.toInt(), 0xFF0000FF.toInt(), 0xFFFFFF00.toInt(), null, path, strokeP, fillP)
            } else {
                val (tl, tr, br, bl) = if (corners == "even") List(4) { 12f } else listOf(16f, 12f, 8f, 4f)
                val radii = floatArrayOf(tl, tl, tr, tr, br, br, bl, bl)
                borderCont.setCornerRadiiPx(radii, drawViaPath = false)
                borderCont.setBorder(4f, 4f, 4f, 4f, ink, ink, ink, ink)
                drawBoxBorders(refCanvas, 120f, 80f, 4f, 4f, 4f, 4f, ink, ink, ink, ink, radii.copyOf(), path, strokeP, fillP)
            }
            repeat(2) { frame ->
                val drawn = Canvas().also(borderCont::draw)
                requireEquals(refCanvas.ops.map { it.toString() }, drawn.ops.map { it.toString() }, "border corners=$corners frame=$frame")
            }
        }
        host.onDestroy()
    }

    private fun testOrdinaryDisabledHideCleanupInertAndFastExitAccessibility() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val am = ctx.getAccessibilityManagerForTest()
        am.setEnabledForTest(true)
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(400, 400) }
        rootLayout.addView(canvasView)
        val scene = SceneState()
        var mountedGroup: RecordingChildView? = null
        val host = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = rootLayout,
            scene = scene,
            canvasView = canvasView,
            onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = { mc -> TestNativeModule(mc) { _, _ -> RecordingChildView(ctx).also { mountedGroup = it } } },
            moduleContext = syncModuleContext(ctx),
        )

        // 1. Ordinary disabled binding (no custom bypass provider) cleans up layout listener and
        // descendant delegates when hidden without changing props.
        addNode(scene, 1, w = 200f, h = 200f, children = intArrayOf(2))
        val nv = addNode(scene, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 80f, flags = FLAG_DISABLED)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(2)
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        host.applyTail(encodeExnvTail(true, upserts = listOf(Triple(2, "test-box", "{}"))), deltaWhole = true)
        host.sync(failClosed = true)

        val container = (rootLayout.getChildAt(0) as NativeViewport).container
        val group = requireNotNull(mountedGroup)
        val clickableChild = View(ctx).apply { isClickable = true }
        group.addView(clickableChild)
        container.addChildrenForAccessibility(ArrayList())
        requireEquals(1, container.viewTreeObserver.listenerCountForTest(), "ordinary disabled binding attaches layout listener")
        requireTrue(clickableChild.accessibilityDelegate != null) { "ordinary disabled binding wraps descendant delegate" }

        nv.flags = FLAG_DISABLED or FLAG_COVERED
        scene.nativeViewLayoutSeq++
        host.sync(failClosed = true)
        requireEquals(View.GONE, container.visibility, "ordinary disabled binding hidden on cover")
        requireEquals(0, container.viewTreeObserver.listenerCountForTest(), "hiding ordinary disabled binding detaches layout listener")
        requireEquals(null, clickableChild.accessibilityDelegate, "hiding ordinary disabled binding restores descendant delegate")

        // 2. Visible disabled + inert binding attaches no layout listener and never mutates isEnabled.
        val bypassProvider = object : AccessibilityNodeProvider() {}
        group.customBypassProvider = bypassProvider
        nv.flags = FLAG_DISABLED
        nv.inert = true
        scene.nativeViewLayoutSeq++
        host.sync(failClosed = true)
        requireEquals(View.VISIBLE, container.visibility, "disabled inert binding remains visible")
        requireEquals(0, container.viewTreeObserver.listenerCountForTest(), "inert disabled binding attaches zero layout listeners")
        requireEquals(true, group.isEnabled, "inert disabled binding does not mutate child isEnabled")
        requireEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS, container.importantForAccessibility, "inert hides descendants")

        // 3. Fast-exit skips delegate walk when accessibility is OFF, then reconciles on accessibility ON.
        group.customBypassProvider = null
        nv.flags = 0
        nv.inert = false
        scene.nativeViewLayoutSeq++
        am.setEnabledForTest(false)
        host.sync(failClosed = true)
        group.accessibilityDelegate = null
        host.sync(failClosed = false)
        requireEquals(null, group.accessibilityDelegate, "fast-exit skips accessibility delegate walk while ax OFF")
        am.setEnabledForTest(true)
        requireTrue(group.accessibilityDelegate is SharedNativeModuleState.ChildAccessibilityDelegate) {
            "accessibility ON listener immediately restores root ChildAccessibilityDelegate"
        }
        host.onDestroy()
    }
}
