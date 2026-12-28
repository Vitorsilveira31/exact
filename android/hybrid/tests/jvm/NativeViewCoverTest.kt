package exact.android

import android.content.Context
import android.graphics.Canvas
import android.view.MotionEvent
import android.view.View
import android.widget.FrameLayout
import exact.android.NativeViewHardeningTest.addNode
import exact.android.NativeViewHardeningTest.encodeExnvTail
import exact.android.NativeViewHardeningTest.requireEquals
import exact.android.NativeViewHardeningTest.requireTrue

/** Native views that other content covers, and the touches and pictures that this decides. */
internal object NativeViewCoverTest {
    fun runAll() {
        testCoveredIncomingRouteNativeViewDetectedBySpecAncestorCheckNotVisibleCheck()
        testPropagateClearsInGroupRespectsFullAndPartialOpaqueSiblings()
        testStatefulCancelThrowDoesNotCrashNextDownGesture()
        testHitVirtualAtNativeViewsMatchesHitVirtualNodeParity()
        testRetiredVideoMediaOmitsBackdropClear()
        testDeeplyNestedCoverHidesNativeViewFromTalkBackBeyondFourLevels()
    }

    private fun testCoveredIncomingRouteNativeViewDetectedBySpecAncestorCheckNotVisibleCheck() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(300, 300) }
        rootLayout.addView(canvasView)
        val s = SceneState().apply { trackNativeViews = true }
        addNode(s, 1, w = 300f, h = 300f, flags = FLAG_COVERED, children = intArrayOf(2))
        addNode(s, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        addNode(s, 3, w = 300f, h = 300f)
        addNode(s, 4, w = 300f, h = 300f, flags = FLAG_DIALOG_ROOT, children = intArrayOf(5))
        addNode(s, 5, parentId = 4, kind = KIND_NATIVE_VIEW, w = 80f, h = 80f)
        s.roots = intArrayOf(1, 3, 4)
        s.nativeViewIds = hashSetOf(2, 5)

        val mc = ExactModuleContext(ctx, postDelayedHook = { _, _ -> }, removeCallbacksHook = {}, postMainHook = { it() })
        val mod = object : ExactModule(mc) {
            override val views: Map<String, ExactNativeFactory> = mapOf(
                "box" to ExactNativeFactory { _, _, ev ->
                    object : ExactNativeInstance(ev) {
                        override val view = View(ctx)
                        override fun setProps(props: Map<String, String>) {}
                        override fun destroy() {}
                    }
                },
            )
        }
        val host = ExactNativeViewHost(
            context = ctx,
            packageName = "dev.exact.test",
            rootLayout = rootLayout,
            scene = s,
            canvasView = canvasView,
            onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = { mod },
            moduleContext = mc,
        )
        host.applyTail(
            encodeExnvTail(true, listOf(Triple(2, "box", "{}"), Triple(5, "box", "{}"))),
            deltaWhole = true,
        )
        host.sync(failClosed = true)

        requireEquals(false, host.isNativeViewAncestor(1), "covered route excluded from visible draw/cache ancestor set")
        requireEquals(true, host.isAnyNativeViewSpecAncestor(1), "covered incoming route detected for Predictive Back")
        requireEquals(true, host.isAnyNativeViewSpecAncestor(2), "covered incoming native leaf detected for Predictive Back")
        requireEquals(false, host.isAnyNativeViewSpecAncestor(3), "active plain route has no native views")
        requireEquals(false, host.isAnyNativeViewSpecAncestor(4), "dialog root excluded from main-canvas spec ancestor check")
        requireEquals(false, host.isAnyNativeViewSpecAncestor(5), "dialog native leaf excluded from main-canvas spec ancestor check")
        requireTrue(canvasView.nativeViewSpecAncestorCheck?.invoke(1) == true) {
            "host wires nativeViewSpecAncestorCheck on canvasView"
        }
        host.onDestroy()
        requireEquals(null, canvasView.nativeViewSpecAncestorCheck, "onDestroy clears nativeViewSpecAncestorCheck")
    }

    private fun testPropagateClearsInGroupRespectsFullAndPartialOpaqueSiblings() {
        // Case A: Full opaque sibling Mid inside translucent G(0.5) covers earlier underlay V1 -> do NOT hoist CLEAR past G.
        val sFull = SceneState().apply { trackNativeViews = true }
        addNode(sFull, 1, w = 200f, h = 200f, children = intArrayOf(2)).apply { bgColor = 0xFF00AA00.toInt() }
        addNode(sFull, 2, parentId = 1, w = 100f, h = 100f, opacity = 0.5f, children = intArrayOf(3, 4, 5))
        addNode(sFull, 3, parentId = 2, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        addNode(sFull, 4, parentId = 2, kind = KIND_BOX, w = 100f, h = 100f).apply { bgColor = 0xFF0000FF.toInt() }
        addNode(sFull, 5, parentId = 2, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f, opacity = 0.5f)
        sFull.roots = intArrayOf(1)
        val planFull = resolveNativeBackdropPlan(sFull, 5)
        val gIdxFull = planFull.layers.indexOfFirst { !it.isClear && it.groupChildren.isEmpty() && it.alpha < 0.999f }
        requireTrue(gIdxFull >= 1) { "translucent group layer present after root" }
        requireTrue(planFull.layers.subList(0, gIdxFull).none { it.isClear }) {
            "fully covered earlier underlay V1 must NOT hoist CLEAR before translucent group G"
        }

        // Case B: Partial opaque sibling Mid [0,0,50,100] inside G(0.5) -> hoisted CLEAR carries clipOut for Mid.
        val sPart = SceneState().apply { trackNativeViews = true }
        addNode(sPart, 1, w = 200f, h = 200f, children = intArrayOf(2)).apply { bgColor = 0xFF00AA00.toInt() }
        addNode(sPart, 2, parentId = 1, w = 100f, h = 100f, opacity = 0.5f, children = intArrayOf(3, 4, 5))
        addNode(sPart, 3, parentId = 2, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        addNode(sPart, 4, parentId = 2, kind = KIND_BOX, w = 50f, h = 100f).apply { bgColor = 0xFF0000FF.toInt() }
        addNode(sPart, 5, parentId = 2, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f, opacity = 0.5f)
        sPart.roots = intArrayOf(1)
        val planPart = resolveNativeBackdropPlan(sPart, 5)
        val gIdxPart = planPart.layers.indexOfFirst { !it.isClear && it.groupChildren.isEmpty() && it.alpha < 0.999f }
        val hoisted = planPart.layers.subList(0, gIdxPart).filter { it.isClear }
        requireEquals(1, hoisted.size, "partially covered V1 hoists one CLEAR before G")
        requireEquals(1, hoisted[0].clipOut.size, "hoisted CLEAR clips out partial opaque sibling Mid")
        requireEquals(50f, hoisted[0].clipOut[0].rightDp, "clipOut matches Mid right bound")

        // Verify container dispatchDraw executes clipOutRect before the hoisted CLEAR op.
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val container = ExactNativeContainer(ctx).apply {
            setSizeForTest(100, 100)
            setBackdropLayers(planPart.layers, 1f, planPart.needsRootSaveLayer, planPart.finalCutouts)
        }
        val canvas = Canvas()
        container.draw(canvas)
        val clipOutIdx = canvas.ops.indexOfFirst { it.op == "clipOutRect" && it.r == 50f }
        val clearIdx = canvas.ops.indexOfFirst { it.isClear }
        requireTrue(clipOutIdx >= 0 && clearIdx > clipOutIdx) {
            "hoisted CLEAR draws with Mid clipped out via clipOutRect (clipOutIdx=$clipOutIdx, clearIdx=$clearIdx)"
        }

        // Case C: Opaque Mid inside a nested translucent group G2(0.5) does NOT occlude outer V1 in G1(0.5).
        val sNested = SceneState().apply { trackNativeViews = true }
        addNode(sNested, 1, w = 200f, h = 200f, children = intArrayOf(2)).apply { bgColor = 0xFF00AA00.toInt() }
        addNode(sNested, 2, parentId = 1, w = 100f, h = 100f, opacity = 0.5f, children = intArrayOf(3, 4))
        addNode(sNested, 3, parentId = 2, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        addNode(sNested, 4, parentId = 2, w = 100f, h = 100f, opacity = 0.5f, children = intArrayOf(5, 6))
        addNode(sNested, 5, parentId = 4, kind = KIND_BOX, w = 100f, h = 100f).apply { bgColor = 0xFF0000FF.toInt() }
        addNode(sNested, 6, parentId = 4, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f, opacity = 0.5f)
        sNested.roots = intArrayOf(1)
        val planNested = resolveNativeBackdropPlan(sNested, 6)
        val g1Idx = planNested.layers.indexOfFirst { !it.isClear && it.groupChildren.isEmpty() && it.alpha < 0.999f }
        val hoistedNested = planNested.layers.subList(0, g1Idx).filter { it.isClear }
        requireEquals(1, hoistedNested.size, "outer V1 still hoists CLEAR past G1 when Mid is inside translucent G2")
        requireEquals(0, hoistedNested[0].clipOut.size, "Mid inside translucent G2 does not clip out outer V1")

        // Case D: Earlier sibling translucent group SibG(0.5) -> [V1, Mid(opaque full)] before NV2(0.5).
        val sSib = SceneState().apply { trackNativeViews = true }
        addNode(sSib, 1, w = 200f, h = 200f, children = intArrayOf(2, 5)).apply { bgColor = 0xFF00AA00.toInt() }
        addNode(sSib, 2, parentId = 1, w = 100f, h = 100f, opacity = 0.5f, children = intArrayOf(3, 4))
        addNode(sSib, 3, parentId = 2, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        addNode(sSib, 4, parentId = 2, kind = KIND_BOX, w = 100f, h = 100f).apply { bgColor = 0xFF0000FF.toInt() }
        addNode(sSib, 5, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f, opacity = 0.5f)
        sSib.roots = intArrayOf(1)
        val planSib = resolveNativeBackdropPlan(sSib, 5)
        val sibGroupIdx = planSib.layers.indexOfFirst { it.groupChildren.isNotEmpty() }
        requireTrue(sibGroupIdx >= 1) { "sibling translucent group preserved" }
        requireTrue(planSib.layers.subList(0, sibGroupIdx).none { it.isClear }) {
            "fully covered V1 inside earlier sibling translucent group does not hoist CLEAR before SibG"
        }
    }

    private fun testStatefulCancelThrowDoesNotCrashNextDownGesture() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        var downCount = 0
        var cancelCount = 0
        val hostile = object : View(ctx) {
            override fun dispatchTouchEvent(ev: MotionEvent): Boolean {
                return when (ev.actionMasked) {
                    MotionEvent.ACTION_DOWN -> {
                        downCount++
                        true
                    }
                    MotionEvent.ACTION_CANCEL -> {
                        cancelCount++
                        throw IllegalStateException("hostile_cancel_secret_123")
                    }
                    else -> true
                }
            }
        }
        val container = ExactNativeContainer(ctx).apply {
            logTag = "hostile"
            setSizeForTest(120, 120)
            addView(hostile)
        }
        // Gesture 1: DOWN accepted, then synthetic CANCEL throws; stateful ViewGroup must NOT retain target.
        requireTrue(container.dispatchTouchEvent(MotionEvent.obtain(10L, 10L, MotionEvent.ACTION_DOWN, 20f, 20f, 0))) {
            "first DOWN handled"
        }
        container.cancelActiveTouch()
        requireEquals(1, cancelCount, "first cancel invoked hostile child")

        // Gesture 2: next DOWN must succeed cleanly without re-sending cancel or propagating an uncaught throw.
        requireTrue(container.dispatchTouchEvent(MotionEvent.obtain(20L, 20L, MotionEvent.ACTION_DOWN, 20f, 20f, 0))) {
            "second DOWN succeeds after throwing CANCEL"
        }
        requireEquals(2, downCount, "second DOWN delivered to child")
        requireEquals(1, cancelCount, "no stale-target CANCEL retried on second DOWN")

        // Platform ACTION_CANCEL throws -> third DOWN still succeeds cleanly.
        requireEquals(
            false,
            container.dispatchTouchEvent(MotionEvent.obtain(20L, 25L, MotionEvent.ACTION_CANCEL, 20f, 20f, 0)),
            "platform ACTION_CANCEL throw is sanitized",
        )
        requireEquals(2, cancelCount, "platform cancel invoked hostile child")
        requireTrue(container.dispatchTouchEvent(MotionEvent.obtain(30L, 30L, MotionEvent.ACTION_DOWN, 20f, 20f, 0))) {
            "third DOWN succeeds after throwing platform CANCEL"
        }
        requireEquals(3, downCount, "third DOWN delivered cleanly")
        requireEquals(2, cancelCount, "no stale-target CANCEL retried on third DOWN")
    }

    private fun testHitVirtualAtNativeViewsMatchesHitVirtualNodeParity() {
        val s = SceneState()
        addNode(s, 1, w = 300f, h = 400f, children = intArrayOf(2, 5, 7))
        // Clipped scrollable container with scrolled buttons.
        addNode(s, 2, parentId = 1, x = 10f, y = 10f, w = 120f, h = 100f, flags = FLAG_SCROLLS, children = intArrayOf(3, 4)).apply {
            scrollY = 40f
            contentHeight = 300f
        }
        addNode(s, 3, parentId = 2, kind = KIND_BUTTON, x = 5f, y = 10f, w = 80f, h = 25f, flags = FLAG_PRESSABLE).apply {
            label = "ScrolledOff"
        }
        addNode(s, 4, parentId = 2, kind = KIND_BUTTON, x = 5f, y = 60f, w = 80f, h = 30f, flags = FLAG_PRESSABLE).apply {
            label = "VisibleInScroll"
        }
        // Clip-enabled box + opaque barrier covering an earlier button.
        addNode(s, 5, parentId = 1, kind = KIND_BUTTON, x = 150f, y = 20f, w = 100f, h = 60f, flags = FLAG_PRESSABLE).apply {
            label = "BehindCover"
        }
        addNode(s, 6, parentId = 1, kind = KIND_BOX, x = 150f, y = 20f, w = 50f, h = 60f).apply {
            bgColor = 0xFF000000.toInt()
        }
        addNode(s, 7, parentId = 1, kind = KIND_BOX, x = 10f, y = 140f, w = 100f, h = 100f, children = intArrayOf(8)).apply {
            clipEnabled = true
            clipX = 10f
            clipY = 10f
            clipW = 40f
            clipH = 40f
        }
        addNode(s, 8, parentId = 7, kind = KIND_BUTTON, x = 0f, y = 0f, w = 100f, h = 100f, flags = FLAG_PRESSABLE).apply {
            label = "ClippedBtn"
        }
        s.nodes[1]!!.children = intArrayOf(2, 5, 6, 7)
        // Dialog root for renderRootOverride parity.
        addNode(s, 9, x = 30f, y = 40f, w = 160f, h = 120f, flags = FLAG_DIALOG_ROOT, children = intArrayOf(10))
        addNode(s, 10, parentId = 9, kind = KIND_BUTTON, x = 20f, y = 20f, w = 60f, h = 40f, flags = FLAG_PRESSABLE).apply {
            label = "SheetBtn"
        }
        s.roots = intArrayOf(1, 9)

        val probes = listOf(
            20f to 20f,
            30f to 45f,
            165f to 40f,
            220f to 40f,
            15f to 145f,
            35f to 165f,
            75f to 165f,
            290f to 390f,
            -5f to 10f,
        )
        for ((x, y) in probes) {
            val base = CanvasAccessibility.hitVirtualAt(s, x, y, 300f, 400f, nativeViewsEnabled = false)
            val nv = hitVirtualAtWithTransforms(
                scene = s,
                xDp = x,
                yDp = y,
                viewW = 300f,
                viewH = 400f,
                transformFor = { null },
                hiddenReorderRowId = 0,
                renderRootOverride = 0,
                nativeViewsEnabled = false,
                includeSentinels = false,
            )
            requireEquals(base, nv, "P11 hitVirtualAt parity at ($x, $y)")
        }
        for ((x, y) in listOf(30f to 30f, 120f to 90f, 250f to 10f)) {
            val baseDlg = CanvasAccessibility.hitVirtualAt(
                s, x, y, 160f, 120f, renderRootOverride = 9, nativeViewsEnabled = false,
            )
            val nvDlg = hitVirtualAtWithTransforms(
                scene = s,
                xDp = x,
                yDp = y,
                viewW = 160f,
                viewH = 120f,
                transformFor = { null },
                hiddenReorderRowId = 0,
                renderRootOverride = 9,
                nativeViewsEnabled = false,
                includeSentinels = false,
            )
            requireEquals(baseDlg, nvDlg, "P11 dialog hitVirtualAt parity at ($x, $y)")
        }
    }

    private fun testRetiredVideoMediaOmitsBackdropClear() {
        val s = SceneState().apply { trackNativeViews = true }
        addNode(s, 1, w = 200f, h = 200f, opacity = 0.5f, children = intArrayOf(2, 3, 4)).apply {
            bgColor = 0xFF00AA00.toInt()
        }
        addNode(s, 2, parentId = 1, kind = KIND_VIDEO, w = 100f, h = 100f).apply {
            bgColor = 0xFF112233.toInt()
        }
        addNode(s, 3, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f, opacity = 0.5f)
        addNode(s, 4, parentId = 1, kind = KIND_VIDEO, w = 100f, h = 100f).apply {
            bgColor = 0xFF445566.toInt()
        }
        s.roots = intArrayOf(1)

        val livePlan = resolveNativeBackdropPlan(s, 3, isUnderlay = { it == 2 })
        requireTrue(livePlan.layers.any { it.isClear }) {
            "live video underlay emits CLEAR cutout behind translucent native view"
        }
        val cache = OcclusionSyncCache()
        val retiredUncached = resolveNativeBackdropPlan(s, 3, cache = null, isUnderlay = { false })
        val retiredCached = resolveNativeBackdropPlan(s, 3, cache = cache, isUnderlay = { false })
        requireTrue(retiredUncached.layers.none { it.isClear }) {
            "retired video media omits CLEAR cutout"
        }
        requireTrue(retiredUncached.layers.none { it.color == 0xFF112233.toInt() }) {
            "retired earlier KIND_VIDEO with bgColor!=0 emits no phantom backdrop fill"
        }
        requireEquals(0, retiredUncached.finalCutouts.size, "retired later KIND_VIDEO emits no phantom finalCutout")
        requireEquals(0, retiredUncached.canvasPunchExclusions.size, "retired later KIND_VIDEO emits no phantom punch exclusion")
        requireEquals(retiredUncached.layers.size, retiredCached.layers.size, "cached/uncached retired-video layers match")
        requireEquals(retiredUncached.finalCutouts.size, retiredCached.finalCutouts.size, "cached/uncached cutouts match")
    }

    private fun testDeeplyNestedCoverHidesNativeViewFromTalkBackBeyondFourLevels() {
        val s = SceneState().apply { trackNativeViews = true }
        addNode(s, 1, w = 200f, h = 200f, children = intArrayOf(2, 3))
        addNode(s, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        // Build 6 transparent non-inert wrappers around an opaque cover (node 9).
        var parent = 1
        for (id in 3..8) {
            addNode(s, id, parentId = parent, kind = KIND_BOX, w = 100f, h = 100f, children = intArrayOf(id + 1))
            parent = id
        }
        addNode(s, 9, parentId = 8, kind = KIND_BOX, w = 100f, h = 100f).apply {
            bgColor = 0xFF112233.toInt()
        }
        s.roots = intArrayOf(1)
        val cache = OcclusionSyncCache()
        requireEquals(
            true,
            s.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, forAccessibility = true, cache = cache),
            "6-level nested opaque cover hides native view from TalkBack",
        )
        requireEquals(
            true,
            s.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, strictOpaqueUnrounded = true, cache = cache),
            "6-level nested opaque cover hides native view visually",
        )
    }
}
