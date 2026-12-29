package exact.android

import android.content.Context
import android.graphics.Canvas
import android.view.InputDevice
import android.view.MotionEvent
import android.view.View
import android.view.accessibility.AccessibilityNodeProvider
import android.widget.FrameLayout
import exact.android.NativeViewHostTest.addNode
import exact.android.NativeViewHostLifecycleTest.requireTrue
import exact.android.NativeViewHostLifecycleTest.requireEquals
import exact.android.NativeViewHostLifecycleTest.setUniformRadius
import exact.android.NativeViewHostLifecycleTest.setBounds
import exact.android.NativeViewHostLifecycleTest.encodeExnvTail
import exact.android.NativeViewHostLifecycleTest.syncModuleContext
import exact.android.NativeViewHostLifecycleTest.RecordingChildView
import exact.android.NativeViewHostLifecycleTest.TestNativeModule

internal object NativeOcclusionTest {
    internal fun testZeroHeightWrapperOcclusionScaleZeroAndPlainAppParity() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        val am = ctx.getAccessibilityManagerForTest()
        am.setEnabledForTest(true)
        am.setTouchExplorationEnabledForTest(true)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }

        // 1. Zero-height non-clipping wrapper (3) with overflowing opaque child (4) occludes lower button (2).
        val s1 = SceneState()
        val g1 = GestureController()
        addNode(s1, 1, w = 200f, h = 200f, children = intArrayOf(2, 3))
        val lowerBtn = addNode(s1, 2, parentId = 1, kind = KIND_BUTTON, x = 0f, y = 0f, w = 100f, h = 50f, flags = FLAG_PRESSABLE)
        lowerBtn.label = "Covered"
        addNode(s1, 3, parentId = 1, x = 0f, y = 0f, w = 100f, h = 0f, children = intArrayOf(4))
        addNode(s1, 4, parentId = 3, x = 0f, y = 0f, w = 100f, h = 60f).bgColor = 0xFF000000.toInt()
        s1.roots = intArrayOf(1)
        requireEquals(true, s1.coveredByLaterSibling(2, 0f, 0f, 100f, 50f, forAccessibility = true), "uncached occlusion sees zero-height wrapper overflow")
        requireEquals(
            true,
            s1.coveredByLaterSibling(2, 0f, 0f, 100f, 50f, forAccessibility = true, cache = OcclusionSyncCache()),
            "cached occlusion sees zero-height wrapper overflow",
        )
        val ax1 = CanvasAccessibility(canvasView, s1, g1, { _, _, _ -> }, { _, _ -> })
        requireTrue(2 !in ax1.exposedVirtualIds()) {
            "collectAx hides button fully covered by overflowing opaque child of zero-height wrapper: ${ax1.exposedVirtualIds()}"
        }

        // A long row of transparent siblings still leaves the wrapper's child in front.
        val gaps = IntArray(48) { addNode(s1, it + 5, parentId = 1).id }
        s1.nodes.getValue(1).children = intArrayOf(2) + gaps + 3
        s1.revision++
        requireTrue(2 !in ax1.exposedVirtualIds()) { "a distant nested cover still hides the button" }
        s1.nodes.getValue(3).apply { height = 100f; flags = FLAG_SCROLLS; scrollY = 400f }
        s1.nodes.getValue(4).y = 400f
        s1.revision++
        requireTrue(2 !in ax1.exposedVirtualIds()) { "a scrolled child can cover the button" }
        s1.nodes.getValue(4).bgColor = 0
        s1.revision++
        requireTrue(2 in ax1.exposedVirtualIds()) { "a transparent cover releases the button" }

        s1.nodes.getValue(5).apply { y = 400f; bgColor = 0xFF000000.toInt() }
        g1.testTransforms = mapOf(5 to GestureController.TransformState().apply { ty = -400f })
        s1.revision++
        requireTrue(2 !in ax1.exposedVirtualIds()) { "a gesture can move another cover into view" }

        // 2. A zero factor rejected consistently across hitTest, collectAx, hitVirtualAt,
        // NativeViewGeometry, and resolveNativeBackdropPlan.
        for (badScale in listOf(0f to 1f, 1f to 0f)) {
            val s2 = SceneState()
            val g2 = GestureController()
            addNode(s2, 1, w = 200f, h = 200f, children = intArrayOf(2, 3))
            val btn = addNode(s2, 2, parentId = 1, kind = KIND_BUTTON, x = 10f, y = 10f, w = 80f, h = 40f, flags = FLAG_PRESSABLE)
            btn.label = "Scaled"
            val nv = addNode(s2, 3, parentId = 1, kind = KIND_NATIVE_VIEW, x = 10f, y = 60f, w = 80f, h = 40f)
            s2.roots = intArrayOf(1)
            val tf: (Int) -> GestureController.TransformState? = { id ->
                if (id == 2 || id == 3) GestureController.TransformState().apply { scale = badScale.first; scaleY = badScale.second } else null
            }
            g2.testTransforms = mapOf(2 to tf(2)!!, 3 to tf(3)!!)
            requireEquals(0, hitTestScene(s2, 0, tf, 50f, 30f).pressableId, "hitTest rejects scale=$badScale")
            val ax2 = CanvasAccessibility(canvasView, s2, g2, { _, _, _ -> }, { _, _ -> })
            requireTrue(2 !in ax2.exposedVirtualIds()) { "collectAx rejects scale=$badScale" }
            requireEquals(AccessibilityNodeProvider.HOST_VIEW_ID, ax2.getVirtualViewAt(50f, 30f), "hitVirtualAt rejects scale=$badScale")
            requireEquals(null, ExactNativeViewHost.projectNativeViewGeometry(s2, nv, transformFor = tf), "projectNativeViewGeometry rejects scale=$badScale")
            requireEquals(0f, resolveNativeBackdropPlan(s2, 3, transformFor = tf).containerAlpha, "backdrop rejects scale=$badScale")
        }

        // A box around (100, 100) turns by 90 degrees with the button around (130, 100) in it.
        val s2b = SceneState()
        val g2b = GestureController()
        addNode(s2b, 1, w = 200f, h = 200f, children = intArrayOf(2))
        addNode(s2b, 2, parentId = 1, x = 50f, y = 80f, w = 100f, h = 40f, children = intArrayOf(3))
        addNode(s2b, 3, parentId = 2, kind = KIND_BUTTON, x = 60f, y = 10f, w = 40f, h = 20f, flags = FLAG_PRESSABLE).label = "Turned"
        s2b.roots = intArrayOf(1)
        s2b.markAncestors(3)
        g2b.testTransforms = mapOf(2 to GestureController.TransformState().apply { rotateDeg = 90f })
        val axTurned = CanvasAccessibility(canvasView, s2b, g2b, { _, _, _ -> }, { _, _ -> })
        requireEquals("90,110,110,150", axTurned.shownBounds(3)?.run { "$left,$top,$right,$bottom" }, "TalkBack outlines the turned button")
        requireEquals(3, axTurned.getVirtualViewAt(100f, 130f), "TalkBack finds the turned button")
        requireTrue(axTurned.getVirtualViewAt(130f, 100f) != 3) { "nothing is left where the button was" }

        // 3. Native-view-enabled build on a screen without live native views (`trackNativeViews = false`):
        // overflow, scale, and hiddenReorderRowId consistency (plain stub parity runs in jvm_regressions.rs).
        val sPlain = SceneState().apply { trackNativeViews = false }
        val gPlain = GestureController()
        addNode(sPlain, 1, w = 200f, h = 200f, children = intArrayOf(2, 3))
        addNode(sPlain, 2, parentId = 1, x = 0f, y = 0f, w = 100f, h = 0f, children = intArrayOf(4))
        val pBtn = addNode(sPlain, 4, parentId = 2, kind = KIND_BUTTON, x = 0f, y = 0f, w = 80f, h = 40f, flags = FLAG_PRESSABLE)
        pBtn.label = "PlainOverflow"
        addNode(sPlain, 3, parentId = 1, x = 0f, y = 0f, w = 80f, h = 40f).bgColor = 0xFF000000.toInt()
        sPlain.roots = intArrayOf(1)
        val axPlain = CanvasAccessibility(canvasView, sPlain, gPlain, { _, _, _ -> }, { _, _ -> })
        requireTrue(4 !in axPlain.exposedVirtualIds()) { "plain app hides covered overflow button" }
        requireEquals(0, hitTestScene(sPlain, 0, { null }, 40f, 20f).pressableId, "plain app blocks covered overflow pointer")
        gPlain.hiddenReorderRowId = 3
        axPlain.markGeometryStale()
        requireTrue(4 in axPlain.exposedVirtualIds()) { "plain app exposes overflow button when covering row lifts" }
        requireEquals(4, axPlain.getVirtualViewAt(40f, 20f), "plain app hitVirtualAt hits un-occluded overflow button")
        requireEquals(4, hitTestScene(sPlain, 0, { null }, 40f, 20f, hiddenReorderRowId = 3).pressableId, "plain app hitTest hits un-occluded overflow button")

        // 4. Rounded & translucent native views over <video> do not trigger strict occlusion, and
        // circular native views expose corner buttons in TalkBack while occluding interior buttons.
        val sMix = SceneState().apply { trackNativeViews = true }
        addNode(sMix, 1, w = 200f, h = 200f, children = intArrayOf(2, 3, 4, 5))
        addNode(sMix, 2, parentId = 1, kind = KIND_VIDEO, x = 0f, y = 0f, w = 100f, h = 100f)
        val cornerBtn = addNode(sMix, 3, parentId = 1, kind = KIND_BUTTON, x = 0f, y = 0f, w = 12f, h = 12f, flags = FLAG_PRESSABLE)
        cornerBtn.label = "Corner"
        val centerBtn = addNode(sMix, 4, parentId = 1, kind = KIND_BUTTON, x = 30f, y = 30f, w = 40f, h = 40f, flags = FLAG_PRESSABLE)
        centerBtn.label = "Center"
        val circleNv = addNode(sMix, 5, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        circleNv.bgColor = 0xFF0000FF.toInt()
        circleNv.setUniformRadius(50f)
        sMix.roots = intArrayOf(1)
        requireEquals(
            false,
            sMix.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, strictOpaqueUnrounded = true),
            "rounded native view does not strictly occlude equal-sized video",
        )
        circleNv.setUniformRadius(0f)
        circleNv.bgColor = 0xF50000FF.toInt()
        requireEquals(
            false,
            sMix.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, strictOpaqueUnrounded = true),
            "translucent (alpha=245) native view does not strictly occlude video",
        )
        circleNv.bgColor = 0xFF0000FF.toInt()
        requireEquals(
            true,
            sMix.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, strictOpaqueUnrounded = true, hiddenReorderRowId = 0),
            "opaque unrounded native view occludes video",
        )
        requireEquals(
            false,
            sMix.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, strictOpaqueUnrounded = true, hiddenReorderRowId = 5),
            "lifted reorder row does not occlude video",
        )

        circleNv.setUniformRadius(50f)
        val axMix = CanvasAccessibility(canvasView, sMix, GestureController(), { _, _, _ -> }, { _, _ -> })
        val mixExposed = axMix.exposedVirtualIds()
        requireTrue(3 in mixExposed) { "TalkBack exposes corner button peeking around circular native view: $mixExposed" }
        requireTrue(4 !in mixExposed) { "TalkBack hides interior button fully covered by circular native view: $mixExposed" }
        requireEquals(3, axMix.getVirtualViewAt(4f, 4f), "TalkBack hitVirtualAt resolves corner button around circular native view")
        val hoverCorner = MotionEvent.obtain(30L, 30L, MotionEvent.ACTION_HOVER_ENTER, 4f, 4f, 0)
        hoverCorner.setSource(InputDevice.SOURCE_TOUCHSCREEN)
        requireEquals(true, axMix.dispatchHoverEvent(hoverCorner), "TalkBack hover claims corner button around circular native view")

        // 5. Overlapping opaque native siblings inside a transparent 0.5-opacity parent cut out
        // the overlap from the lower sibling's opacity group (no 0.75 double-blend).
        val sOvl = SceneState()
        addNode(sOvl, 1, w = 200f, h = 200f, opacity = 0.5f, children = intArrayOf(2, 3))
        val nvLower = addNode(sOvl, 2, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        nvLower.bgColor = 0xFFFF0000.toInt()
        val nvUpper = addNode(sOvl, 3, parentId = 1, kind = KIND_NATIVE_VIEW, x = 50f, y = 0f, w = 100f, h = 100f)
        nvUpper.bgColor = 0xFF0000FF.toInt()
        sOvl.roots = intArrayOf(1)
        val uncachedOvl = resolveNativeBackdropPlan(sOvl, 2, cache = null)
        val cachedOvl = resolveNativeBackdropPlan(sOvl, 2, cache = OcclusionSyncCache())
        requireEquals(0.5f, cachedOvl.containerAlpha, "transparent group folds 0.5 containerAlpha")
        requireEquals(true, cachedOvl.needsRootSaveLayer, "upper native cutout opens rootSave")
        requireEquals(1, uncachedOvl.finalCutouts.size, "lower opaque native view records upper opaque native final cutout")
        requireEquals(1, cachedOvl.finalCutouts.size, "cached backdrop matches uncached for upper opaque native cutout")
        requireEquals(0, cachedOvl.canvasPunchExclusions.size, "upper KIND_NATIVE_VIEW does NOT enter canvasPunchExclusions")
        requireTrue(uncachedOvl.finalCutouts[0].sameAs(cachedOvl.finalCutouts[0])) { "cached and uncached upper native cutout match" }
        val ovlCont = ExactNativeContainer(ctx).apply {
            setSizeForTest(100, 100)
            bgColor = 0xFFFF0000.toInt()
            setBackdropLayers(cachedOvl.layers, 1f, cachedOvl.needsRootSaveLayer, cachedOvl.finalCutouts)
            addView(RecordingChildView(ctx, 0xFF123456.toInt()))
        }
        val ovlCanvas = Canvas()
        ovlCont.draw(ovlCanvas)
        val oSave = ovlCanvas.ops.indexOfFirst { it.op == "saveLayer" }
        val oRed = ovlCanvas.ops.indexOfFirst { it.color == 0xFFFF0000.toInt() }
        val oClear = ovlCanvas.ops.indexOfFirst { it.isClear && it.l == 50f && it.r == 150f }
        val oRestore = ovlCanvas.ops.indexOfLast { it.op == "restore" }
        requireTrue(oSave >= 0 && oRed > oSave && oClear > oRed && oRestore > oClear) {
            "Lower opaque native view opens rootSave -> RED -> CLEAR [50..150] -> restore: ${ovlCanvas.ops}"
        }
        nvUpper.bgColor = 0
        requireEquals(0, resolveNativeBackdropPlan(sOvl, 2, cache = OcclusionSyncCache()).finalCutouts.size, "transparent upper native view never cuts out lower native view")

        // 6. canCull parity (overflow-aware), zero-factor punch-hole skip, and flush right/bottom rounded fullCoverage.
        val sCull = SceneState()
        val nonClipWrapper = addNode(sCull, 1, w = 100f, h = 100f, children = intArrayOf(2))
        val leafChild = addNode(sCull, 2, parentId = 1, w = 50f, h = 50f)
        requireEquals(true, nonClipWrapper.canCull(sCull, null), "in-bounds non-clipping wrapper remains cullable")
        requireEquals(true, leafChild.canCull(sCull, null), "leaf child remains cullable")
        leafChild.y = -150f
        sCull.revision++
        requireEquals(false, nonClipWrapper.canCull(sCull, null), "non-clipping wrapper with overflowing child is never culled")
        nonClipWrapper.clipEnabled = true
        sCull.revision++
        requireEquals(true, nonClipWrapper.canCull(sCull, null), "clipping container remains cullable even with overflowing child")

        val sPunch = SceneState()
        val pRoot = addNode(sPunch, 1, w = 200f, h = 200f, children = intArrayOf(2))
        addNode(sPunch, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        sPunch.roots = intArrayOf(1)
        var punched = 0
        CanvasPrimitives().punchNativeViewDescendantsGeometry(
            canvas = Canvas(),
            scene = sPunch,
            container = pRoot,
            wPx = 200f,
            hPx = 200f,
            density = 1f,
            viewHeightPx = 200f,
            rootOverride = 0,
            hiddenReorderRowId = 0,
            ancestorCheck = { it == 1 },
            isVisible = { true },
            transformFor = { id -> if (id == 2) GestureController.TransformState().apply { scaleY = 0f } else null },
            punchLeaf = { _, _, _, _ -> punched++ },
        )
        requireEquals(0, punched, "punchNativeViewDescendantsGeometry skips native views of no height")

        val sFlush = SceneState()
        val ancFlush = addNode(sFlush, 1, w = 100f, h = 100f, children = intArrayOf(2))
        ancFlush.bgColor = 0xFFFFFFFF.toInt()
        ancFlush.radiusTL = 16f
        ancFlush.radiusTR = 16f
        addNode(sFlush, 2, parentId = 1, kind = KIND_NATIVE_VIEW, x = 50f, y = 50f, w = 50f, h = 50f)
        sFlush.roots = intArrayOf(1)
        val flushPlan = resolveNativeBackdropPlan(sFlush, 2, cache = OcclusionSyncCache())
        requireEquals(1, flushPlan.layers.size, "flush native view inherits white ancestor layer")
        requireEquals(true, flushPlan.layers[0].fullCoverage, "flush right/bottom edge keeps fullCoverage when unrounded on that corner")
    }

    // Evaluates premultiplied Porter-Duff SrcOver + CLEAR + saveLayer/saveLayerAlpha ops at (px, py).
    private fun evalCanvasPixelPremul(ops: List<Canvas.DrawOp>, px: Float, py: Float): FloatArray {
        val stack = ArrayList<Pair<Float, FloatArray>>()
        stack.add(1f to floatArrayOf(0f, 0f, 0f, 0f))
        for (op in ops) {
            when (op.op) {
                "saveLayer" -> stack.add(1f to floatArrayOf(0f, 0f, 0f, 0f))
                "saveLayerAlpha" -> stack.add((op.alpha / 255f) to floatArrayOf(0f, 0f, 0f, 0f))
                "restore" -> if (stack.size > 1) {
                    val (la, src) = stack.removeAt(stack.size - 1)
                    val dst = stack[stack.size - 1].second
                    val sa = src[3] * la
                    for (c in 0..2) dst[c] = src[c] * la + dst[c] * (1f - sa)
                    dst[3] = sa + dst[3] * (1f - sa)
                }
                "drawRect" -> if (px >= op.l && px < op.r && py >= op.t && py < op.b) {
                    val dst = stack[stack.size - 1].second
                    if (op.isClear) {
                        for (c in 0..3) dst[c] = 0f
                    } else {
                        val sa = ((op.color ushr 24) and 0xFF) / 255f
                        val sr = ((op.color ushr 16) and 0xFF) / 255f * sa
                        val sg = ((op.color ushr 8) and 0xFF) / 255f * sa
                        val sb = (op.color and 0xFF) / 255f * sa
                        dst[0] = sr + dst[0] * (1f - sa)
                        dst[1] = sg + dst[1] * (1f - sa)
                        dst[2] = sb + dst[2] * (1f - sa)
                        dst[3] = sa + dst[3] * (1f - sa)
                    }
                }
            }
        }
        return stack[0].second
    }

    internal fun testNestedOpacityPixelBlendingRoundedAxOcclusionViewportClipAndOverflowCull() {
        val ctx = Context().apply { resources.displayMetrics.density = 1f }
        // 1. Nested opacity groups: P(WHITE) -> G1(0.5, GREEN) -> G2(0.5) -> [NV(BLUE), Canvas RED (50..100)].
        // Verify exact composited RGBA: x=25 is 0.25 BLUE + 0.25 GREEN + 0.50 WHITE; x=75 is 0.25 RED + 0.25 GREEN + 0.50 WHITE!
        val sNest = SceneState()
        addNode(sNest, 1, w = 200f, h = 200f, children = intArrayOf(2)).bgColor = 0xFFFFFFFF.toInt()
        addNode(sNest, 2, parentId = 1, w = 200f, h = 200f, opacity = 0.5f, children = intArrayOf(3)).bgColor = 0xFF00FF00.toInt()
        addNode(sNest, 3, parentId = 2, w = 200f, h = 200f, opacity = 0.5f, children = intArrayOf(4, 5))
        addNode(sNest, 4, parentId = 3, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f).bgColor = 0xFF0000FF.toInt()
        addNode(sNest, 5, parentId = 3, x = 50f, y = 0f, w = 50f, h = 100f).bgColor = 0xFFFF0000.toInt()
        sNest.roots = intArrayOf(1)
        val fade = GestureController.TransformState().apply { opacityOverride = 0.5f }
        val fading = resolveNativeBackdropPlan(sNest, 4, cache = OcclusionSyncCache()) { if (it == 5) fade else null }
        check(fading.finalCutouts.isEmpty() && fading.canvasPunchExclusions.isEmpty()) { "Translucent card cut out native content" }
        fade.opacityOverride = 0f
        val unseen = resolveNativeBackdropPlan(sNest, 4) { if (it == 3) fade else null }
        check(unseen.containerAlpha == 1f && unseen.layers.isNotEmpty()) { "A fade from zero opened a hole in the page" }
        fade.opacityOverride = 0.5f
        val nestPlan = resolveNativeBackdropPlan(sNest, 4, cache = OcclusionSyncCache())
        requireEquals(true, nestPlan.needsRootSaveLayer, "nested opacity group cutout requires rootSave")
        requireEquals(1, nestPlan.finalCutouts.size, "nested opacity group emits finalCutout for RED")
        requireEquals(1, nestPlan.canvasPunchExclusions.size, "nested opacity group emits canvasPunchExclusion for RED")

        val nestCont = ExactNativeContainer(ctx).apply {
            setSizeForTest(100, 100)
            bgColor = 0xFF0000FF.toInt()
            setBackdropLayers(nestPlan.layers, 1f, nestPlan.needsRootSaveLayer, nestPlan.finalCutouts)
        }
        val nestCanvas = Canvas()
        nestCont.draw(nestCanvas)
        val nvUncovered = evalCanvasPixelPremul(nestCanvas.ops, 25f, 50f)
        val nvCovered = evalCanvasPixelPremul(nestCanvas.ops, 75f, 50f)
        requireTrue(kotlin.math.abs(nvUncovered[0] - 0.50f) < 0.02f &&
            kotlin.math.abs(nvUncovered[1] - 0.75f) < 0.02f &&
            kotlin.math.abs(nvUncovered[2] - 0.75f) < 0.02f &&
            kotlin.math.abs(nvUncovered[3] - 1.00f) < 0.02f) {
            "Uncovered NV pixel must be 0.25 BLUE + 0.25 GREEN + 0.50 WHITE, got ${nvUncovered.toList()}"
        }
        requireTrue(nvCovered[3] < 0.001f) {
            "Covered NV pixel inside nested opacity group must be cleared to alpha=0, got ${nvCovered.toList()}"
        }
        // Verify BackdropClipOutScratch emits clipOutRect [50..100] on Canvas punch (leaving Canvas untouched in x=50..100 -> 0.25 RED + 0.25 GREEN + 0.50 WHITE).
        val clipCanvas = Canvas()
        val scratch = BackdropClipOutScratch()
        val clipSave = scratch.clipOutAll(clipCanvas, nestPlan.canvasPunchExclusions, 1f, 100f, 100f)
        requireTrue(clipSave >= 0 && clipCanvas.ops.any { it.op == "clipOutRect" && it.l == 50f && it.r == 100f }) {
            "Canvas punch clipOut excludes RED sibling [50..100]: ${clipCanvas.ops}"
        }
        // Rotated rounded Canvas cutout uses clipOutPath.
        val rotCut = NativeViewProjection.BackdropLayer(
            fullCoverage = false, leftDp = 0f, topDp = 0f, rightDp = 40f, bottomDp = 40f,
            radiiDp = FloatArray(8) { 8f }, relMatrix = floatArrayOf(0f, -1f, 60f, 1f, 0f, 10f, 0f, 0f, 1f),
            clipRectDp = floatArrayOf(0f, 0f, 100f, 100f),
        )
        val rotCanvas = Canvas()
        scratch.clipOutAll(rotCanvas, listOf(rotCut), 1f, 100f, 100f)
        requireTrue(rotCanvas.ops.any { it.op == "clipOutPath" }) { "Rotated rounded cutout emits clipOutPath: ${rotCanvas.ops}" }

        // 2. Rounded canvas card hides smaller native view from TalkBack & traversal anchors; peeking corner stays exposed.
        val rootLayout = FrameLayout(ctx)
        val canvasView = ExactCanvasView(ctx).apply { setSizeForTest(200, 200) }
        rootLayout.addView(canvasView)
        val sAx = SceneState()
        addNode(sAx, 1, w = 200f, h = 200f, children = intArrayOf(2, 3, 4))
        val nvCtrl = addNode(sAx, 2, parentId = 1, kind = KIND_NATIVE_VIEW, x = 50f, y = 50f, w = 80f, h = 80f)
        val card = addNode(sAx, 3, parentId = 1, x = 0f, y = 0f, w = 200f, h = 200f).apply {
            bgColor = 0xFFFFFFFF.toInt()
            setUniformRadius(24f)
        }
        addNode(sAx, 4, parentId = 1, kind = KIND_BUTTON, x = 0f, y = 180f, w = 100f, h = 20f, flags = FLAG_PRESSABLE).label = "After"
        sAx.roots = intArrayOf(1)
        sAx.nativeViewIds = hashSetOf(2)
        val mod = TestNativeModule(syncModuleContext(ctx)) { _, _ -> RecordingChildView(ctx) }
        val host = ExactNativeViewHost(ctx, "com.example.test", rootLayout, sAx, canvasView, { _, _, _, _, _ -> }, moduleFactory = { mod }, moduleContext = syncModuleContext(ctx))
        host.applyTail(encodeExnvTail(whole = true, upserts = listOf(Triple(2, "test-box", "{}"))), deltaWhole = true)
        host.sync(failClosed = true)
        val nvCont = (rootLayout.getChildAt(0) as NativeViewport).container
        requireEquals(View.VISIBLE, nvCont.visibility, "rounded card does not hide native view visually")
        requireEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS, nvCont.importantForAccessibility, "native view fully inside rounded card opaque interior is hidden from TalkBack")
        requireEquals(true, nvCont.hideAccessibilityHover, "native view fully inside rounded card suppresses Explore-by-Touch hover")
        card.setUniformRadius(0f)
        canvasView.samples = mapOf(card.id to fade)
        for (alpha in listOf(0f, 0.5f, 1f)) {
            fade.opacityOverride = alpha
            host.sync()
            requireEquals(if (alpha < 1f) View.VISIBLE else View.GONE, nvCont.visibility, "card at $alpha")
        }
        canvasView.samples = emptyMap()
        // Move native view into circular card's transparent corner -> exposed to TalkBack again!
        card.setUniformRadius(100f)
        nvCtrl.setBounds(0f, 0f, 40f, 40f)
        sAx.nativeViewLayoutSeq++
        host.sync()
        requireEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO, nvCont.importantForAccessibility, "native view peeking out circular corner is exposed to TalkBack")
        requireEquals(false, nvCont.hideAccessibilityHover, "peeking native view accepts Explore-by-Touch hover")

        // 3. Circular non-interactive canvas overlay passes transparent corners to native view in BOTH touch and TalkBack;
        //    pressable pill button stays rectangular consistently across BOTH touch and TalkBack.
        val sHit = SceneState().apply { trackNativeViews = true }
        addNode(sHit, 1, w = 100f, h = 100f, children = intArrayOf(2, 3))
        addNode(sHit, 2, parentId = 1, kind = KIND_NATIVE_VIEW, x = 0f, y = 0f, w = 100f, h = 100f)
        val circleOverlay = addNode(sHit, 3, parentId = 1, x = 0f, y = 0f, w = 100f, h = 100f, flags = 0).apply {
            bgColor = 0xFFFFFFFF.toInt()
            setUniformRadius(50f)
        }
        sHit.roots = intArrayOf(1)
        val cornerHit = hitTestScene(sHit, 0, { null }, 4f, 4f, nativeViewsEnabled = true)
        val centerHit = hitTestScene(sHit, 0, { null }, 50f, 50f, nativeViewsEnabled = true)
        requireEquals(2, cornerHit.nativeViewId, "tap in circular card transparent corner reaches native view beneath")
        requireEquals(0, centerHit.nativeViewId, "tap in circular card center blocks native view beneath")
        requireEquals(true, centerHit.hitAny, "tap in circular card center hits canvas card")
        val am = ctx.getAccessibilityManagerForTest()
        am.setEnabledForTest(true)
        am.setTouchExplorationEnabledForTest(true)
        val axHit = CanvasAccessibility(ExactCanvasView(ctx).apply { setSizeForTest(100, 100) }, sHit, GestureController(), { _, _, _ -> }, { _, _ -> })
        val hoverCardCorner = MotionEvent.obtain(40L, 40L, MotionEvent.ACTION_HOVER_ENTER, 4f, 4f, 0).apply { setSource(InputDevice.SOURCE_TOUCHSCREEN) }
        val hoverCardCenter = MotionEvent.obtain(41L, 41L, MotionEvent.ACTION_HOVER_ENTER, 50f, 50f, 0).apply { setSource(InputDevice.SOURCE_TOUCHSCREEN) }
        requireEquals(false, axHit.dispatchHoverEvent(hoverCardCorner), "TalkBack corner passes through circular card to native view")
        requireEquals(true, axHit.dispatchHoverEvent(hoverCardCenter), "TalkBack center hits opaque circular card barrier")
        // Pressable pill button matches Android rectangular hit bounds in both touch and TalkBack.
        circleOverlay.flags = FLAG_PRESSABLE
        requireEquals(3, hitTestScene(sHit, 0, { null }, 4f, 4f, nativeViewsEnabled = true).pressableId, "pressable pill button keeps rectangular touch bounds")
        requireEquals(3, CanvasAccessibility.hitVirtualAt(sHit, 4f, 4f, 100f, 100f, nativeViewsEnabled = true), "pressable pill button keeps rectangular TalkBack bounds")

        // 4. Offscreen native view under non-clipping parent hides via viewport clipping & releases hardware layer.
        nvCtrl.x = 300f
        nvCtrl.y = 0f
        sAx.nativeViewLayoutSeq++
        host.sync()
        requireEquals(View.GONE, nvCont.visibility, "offscreen native view beyond canvas viewport hides")
        requireEquals(0, canvasView.hardwareLayerAcquireCount, "offscreen hidden native view releases hardware layer")
        nvCtrl.x = 10f
        nvCtrl.y = 10f
        nvCtrl.flags = FLAG_DISABLED
        sAx.nativeViewLayoutSeq++
        host.sync()
        requireEquals(View.VISIBLE, nvCont.visibility, "returning onscreen restores visibility")
        requireEquals(1, canvasView.hardwareLayerAcquireCount, "returning onscreen re-acquires hardware layer")

        // 5. Fast-exit sync() reconciles replaced descendant delegate on disabled native view AND preserves canvasPunchExclusions!
        val mountedChild = mod.instances[1]!!.view as RecordingChildView
        val sub = View(ctx)
        mountedChild.addView(sub)
        // Put root in translucent group with opaque later Canvas sibling so canvasPunchExclusions is non-empty!
        sAx.nodes[1]!!.opacity = 0.5f
        card.setBounds(50f, 0f, 50f, 100f)
        card.setUniformRadius(0f)
        nvCtrl.setBounds(0f, 0f, 100f, 100f)
        sAx.nativeViewLayoutSeq++
        host.sync()
        host.sync() // fast-exit path: specsVersion/layoutSeq unchanged!
        requireTrue(sub.accessibilityDelegate is SharedNativeModuleState.ChildAccessibilityDelegate) {
            "fast-exit sync() must install disabled descendant accessibility wrapper"
        }
        val postFastExitClipCanvas = Canvas()
        val fastExitSave = canvasView.nativeViewPunchClipOut?.invoke(postFastExitClipCanvas, 2, 1f, 100f, 100f) ?: -1
        requireTrue(fastExitSave >= 0 && postFastExitClipCanvas.ops.any { it.op == "clipOutRect" && it.l == 50f && it.r == 100f }) {
            "fast-exit accessibility reconciliation must NOT clear canvasPunchExclusions: ${postFastExitClipCanvas.ops}"
        }

        // 6. Later KIND_VIDEO with opaque bgColor does NOT strictly occlude earlier KIND_NATIVE_VIEW;
        //    on sheets (rootOverride != 0), earlier KIND_VIDEO paints its bgColor rather than punching CLEAR.
        val sVid = SceneState()
        addNode(sVid, 1, w = 100f, h = 100f, children = intArrayOf(2, 3))
        addNode(sVid, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f)
        addNode(sVid, 3, parentId = 1, kind = KIND_VIDEO, w = 100f, h = 100f).bgColor = 0xFF000000.toInt()
        sVid.roots = intArrayOf(1)
        requireEquals(false, sVid.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, strictOpaqueUnrounded = true, cache = null), "KIND_VIDEO never strictly occludes earlier native view (uncached)")
        requireEquals(false, sVid.coveredByLaterSibling(2, 0f, 0f, 100f, 100f, strictOpaqueUnrounded = true, cache = OcclusionSyncCache()), "KIND_VIDEO never strictly occludes earlier native view (cached)")

        val sSheetVid = SceneState()
        addNode(sSheetVid, 10, w = 100f, h = 100f, flags = FLAG_DIALOG_ROOT, children = intArrayOf(11, 12))
        addNode(sSheetVid, 11, parentId = 10, kind = KIND_VIDEO, w = 100f, h = 100f).bgColor = 0xFF112233.toInt()
        addNode(sSheetVid, 12, parentId = 10, kind = KIND_NATIVE_VIEW, w = 100f, h = 100f, opacity = 0.5f)
        sSheetVid.roots = intArrayOf(10)
        val sheetPlan = resolveNativeBackdropPlan(sSheetVid, 12, rootOverride = 10, cache = OcclusionSyncCache())
        requireTrue(sheetPlan.layers.none { it.isClear } && sheetPlan.layers.any { it.color == 0xFF112233.toInt() }) {
            "sheet backdrop treats KIND_VIDEO as painted placeholder (no CLEAR): layers=${sheetPlan.layers.map { it.color to it.isClear }}"
        }

        // 7. 1,000-row scroll list keeps O(1) culling on all 999 normal non-clipping parent rows and only disables it on the 1 overflowing row.
        val sList = SceneState()
        val rowCount = 1000
        val rowIds = IntArray(rowCount) { it + 2 }
        addNode(sList, 1, w = 360f, h = 800f, flags = FLAG_SCROLLS, children = rowIds)
        for (i in 0 until rowCount) {
            val rid = i + 2
            val cid = rowCount + 2 + i
            addNode(sList, rid, parentId = 1, y = i * 60f, w = 360f, h = 60f, children = intArrayOf(cid))
            addNode(sList, cid, parentId = rid, y = if (i == 500) -150f else 10f, w = 300f, h = 40f)
        }
        sList.roots = intArrayOf(1)
        var nonCullable = 0
        for (rid in rowIds) if (!sList.nodes[rid]!!.canCull(sList, null)) nonCullable++
        requireEquals(1, nonCullable, "only the 1 row with an overflowing child disables culling out of 1,000 non-clipping parent rows")
        requireEquals(false, sList.nodes[502]!!.canCull(sList, null), "overflowing row 500 is not culled")

        // 8. Non-finite ExactModuleContext.after rejects loudly (P13), safe host diagnostics preserve message,
        //    cyclic traversal graph terminates cleanly, and onDestroy clears canvas callbacks.
        var infRejected = false
        try {
            syncModuleContext(ctx).after(Double.POSITIVE_INFINITY) {}
        } catch (e: IllegalArgumentException) {
            infRejected = e.message == "ExactModuleContext.after delay must be finite"
        }
        requireTrue(infRejected) { "ExactModuleContext.after(+Infinity) must throw IllegalArgumentException (P13)" }
        val safeLog = ExactNativeViewHost.formatNativeViewErrorLog("x-box", "module", IllegalArgumentException("ExactNativeFactory.firstFrame is not supported on Android"))
        requireTrue(safeLog.contains("ExactNativeFactory.firstFrame is not supported on Android")) { "safe host diagnostic preserved: $safeLog" }
        val redactedLog = ExactNativeViewHost.formatNativeViewErrorLog("x-box", "create", IllegalStateException("user_secret_token_99"))
        requireTrue(!redactedLog.contains("user_secret_token_99")) { "arbitrary module exception message stays redacted: $redactedLog" }

        val sCyc = SceneState()
        addNode(sCyc, 1, w = 100f, h = 100f, children = intArrayOf(2))
        addNode(sCyc, 2, parentId = 1, kind = KIND_NATIVE_VIEW, w = 50f, h = 50f, children = intArrayOf(1))
        sCyc.roots = intArrayOf(1)
        val cycAnchors = computeNativeViewTraversalNeighbors(sCyc, setOf(2))
        requireEquals(1, cycAnchors.size, "cyclic traversal graph terminates and returns anchor for node 2")
        host.onDestroy()
        requireEquals(null, canvasView.nativeViewAncestorCheck, "onDestroy clears nativeViewAncestorCheck")
        requireEquals(null, canvasView.nativeViewPreLayerPunch, "onDestroy clears nativeViewPreLayerPunch")
        requireEquals(null, canvasView.nativeViewPunchClipOut, "onDestroy clears nativeViewPunchClipOut")
        requireEquals(null, canvasView.hasVisibleNativeViewAt, "onDestroy clears hasVisibleNativeViewAt")
    }
}
