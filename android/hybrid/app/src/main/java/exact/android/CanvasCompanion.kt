package exact.android

import android.graphics.Canvas

// Rules of the canvas that hold no state of a view.

/** Whether a control can show its press. Once [released], it does so on a page that its action made inert too. */
internal fun ExactCanvasView.Companion.isRippleTargetLive(
    scene: SceneState, nodeId: Int, generation: Int, rootOverride: Int = 0, released: Boolean = false,
): Boolean =
    isCanvasTargetLive(scene, nodeId, generation, rootOverride, released = released) && scene.nodes[nodeId]?.isDisabled == false

internal fun ExactCanvasView.Companion.exceededTouchSlop(totalDxPx: Float, totalDyPx: Float, touchSlopPx: Float): Boolean =
    totalDxPx * totalDxPx + totalDyPx * totalDyPx > touchSlopPx * touchSlopPx

internal fun ExactCanvasView.Companion.accessibilityScrollAxis(node: SceneNode, forward: Boolean, axis: Int): Int =
    computeCanvasAccessibilityScrollAxis(node, forward, axis)

internal fun ExactCanvasView.Companion.computeAccessibilityScrollStep(node: SceneNode, forward: Boolean, axis: Int = SCROLL_AXIS_NONE): ExactCanvasView.ScrollStepResult? =
    computeCanvasAccessibilityScrollStep(node, forward, axis)

internal fun ExactCanvasView.moveAlong(node: SceneNode, across: Boolean, offset: Float) {
    val report = if (across) node.moveScroll(offset, node.scrollY) else node.moveScroll(node.scrollX, offset)
    scrolledLocally(node)
    if (report) reports.moved(node)
    if (report) reports.offer(node, force = false)
}

internal fun ExactCanvasView.Companion.tryDrawSimpleNode(
    canvas: Canvas,
    scene: SceneState,
    node: SceneNode,
    xPx: Float,
    yPx: Float,
    wPx: Float,
    hPx: Float,
    colClipWPx: Float,
    gt: GestureController.TransformState?,
    isIncomingPreview: Boolean,
    isOutgoingPreview: Boolean,
    primitives: CanvasPrimitives,
): Boolean =
    colClipWPx <= 0f && (gt == null || !gt.hasNonIdentity()) &&
        (!ExactPredictiveBack.ENABLED || (!isIncomingPreview && !isOutgoingPreview)) &&
        primitives.tryDrawSimpleLeaf(canvas, scene, node, xPx, yPx, wPx, hPx)

internal fun ExactCanvasView.nodeHasRenderOverlay(id: Int): Boolean {
    val k = scene.nodes[id]?.kind
    val vidCheck = if (EXACT_NATIVE_VIEWS_ENABLED) (videoSpecAncestorCheck ?: videoAncestorCheck) else videoAncestorCheck
    return k == KIND_VIDEO ||
        (WEB_FRAMES && scene.frames?.hasFrameIn(id) == true) ||
        (nativeViewsEnabled && k == KIND_NATIVE_VIEW) ||
        vidCheck?.invoke(id) == true ||
        (nativeViewsEnabled && (nativeViewSpecAncestorCheck ?: nativeViewAncestorCheck)?.invoke(id) == true)
}

internal fun ExactCanvasView.previewConflictCheck(): ((Int) -> Boolean)? {
    if (WEB_FRAMES) return this::nodeHasRenderOverlay
    if (!EXACT_NATIVE_VIEWS_ENABLED) return videoAncestorCheck
    val vidCheck = videoSpecAncestorCheck ?: videoAncestorCheck
    val nvCheck = nativeViewSpecAncestorCheck ?: nativeViewAncestorCheck ?: return vidCheck
    return { id -> vidCheck?.invoke(id) == true || nvCheck(id) }
}

internal fun ExactCanvasView.isRotatedOverlayChild(child: SceneNode, cgt: GestureController.TransformState?): Boolean =
    (EXACT_NATIVE_VIEWS_ENABLED || WEB_FRAMES) &&
        cgt != null &&
        (cgt.rotateDeg != 0f || cgt.scaled) &&
        (child.kind == KIND_VIDEO ||
            videoAncestorCheck?.invoke(child.id) == true ||
            (nativeViewsEnabled && child.kind == KIND_NATIVE_VIEW))

/** Whether a view behind the canvas shows [node]. */
internal fun ExactCanvasView.isOverlayLeaf(node: SceneNode, wPx: Float, hPx: Float): Boolean =
    (node.kind == KIND_VIDEO && !drawsVideo(node, wPx, hPx)) || (WEB_FRAMES && node.kind == KIND_FRAME) ||
        (nativeViewsEnabled && node.kind == KIND_NATIVE_VIEW)

internal fun ExactCanvasView.punchBeforeLayer(
    canvas: Canvas, node: SceneNode, wPx: Float, hPx: Float, hasVideo: Boolean, hasNativeView: Boolean,
) {
    if (hasVideo) invokePreLayerPunch(videoPreLayerPunch, canvas, node, wPx, hPx)
    if (hasNativeView) invokePreLayerPunch(nativeViewPreLayerPunch, canvas, node, wPx, hPx)
}

private fun ExactCanvasView.invokePreLayerPunch(
    punch: NativeViewPreLayerPunch?, canvas: Canvas, node: SceneNode, wPx: Float, hPx: Float,
) {
    if (!EXACT_HOLES_ENABLED || punch == null) return
    punch(
        canvas, node, wPx, hPx, density, height.toFloat(), gestures.hiddenReorderRowId, ::gestureTransform,
        edges.holes(scene, activeScrollId, ::punchAhead),
    )
}
