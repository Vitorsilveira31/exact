package exact.android

import android.content.Context
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.Outline
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PorterDuff
import android.graphics.PorterDuffXfermode
import android.graphics.Rect
import android.graphics.RectF
import android.os.SystemClock
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewConfiguration
import android.view.ViewOutlineProvider
import android.view.accessibility.AccessibilityEvent
import android.widget.FrameLayout
import kotlin.math.roundToInt

internal class ExactNativeContainer(context: Context) : FrameLayout(context) {
    var logTag: String = ""
    var blockInteraction: Boolean = false
    var blockPointer: Boolean = false
    var allowExploreHoverWhenDisabled: Boolean = false
    var interceptHoverForDisabledProxy: Boolean = false
    var hideAccessibilityHover: Boolean = false
    var touchClipRect: Rect? = null
    internal var syncedWidthPx: Int = 0
    internal var syncedHeightPx: Int = 0
    var handoff: NativeHandoff? = null
    var forwardTouchToCanvas: ((MotionEvent) -> Boolean)? = null
    var onAccessibilityReconcile: (() -> Unit)? = null
    private var clipQuadPx: FloatArray? = null
    private val clipPath = Path()
    private var cornerRadiiPx: FloatArray? = null
    private var clipCornerViaPath: Boolean = false
    private val cornerClipPath = Path()
    private val bgPaint = Paint(Paint.ANTI_ALIAS_FLAG)
    private val borderStrokePaint = BorderStroke(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE }
    private val cutoutPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0xFF000000.toInt()
        xfermode = PorterDuffXfermode(PorterDuff.Mode.CLEAR)
    }
    private val bgRect = RectF()
    private val bgPath = BoxPath()
    private val layerMatrix = Matrix()
    private val childInvMatrix = Matrix()
    private val clearClipScratch = BackdropClipOutScratch()
    private val layerMatrixVals = FloatArray(9)
    private val layerRadiiPx = FloatArray(8)
    private var borderTopPx: Float = 0f
    private var borderRightPx: Float = 0f
    private var borderBottomPx: Float = 0f
    private var borderLeftPx: Float = 0f
    private var borderColorTop: Int = 0
    private var borderColorRight: Int = 0
    private var borderColorBottom: Int = 0
    private var borderColorLeft: Int = 0
    var bgColor: Int = 0
        set(value) {
            if (field != value) {
                field = value
                invalidate()
            }
        }
    private var backdropLayers: List<NativeViewProjection.BackdropLayer> = emptyList()
    private var backdropFinalCutouts: List<NativeViewProjection.BackdropLayer> = emptyList()
    private var backdropDensity: Float = 1f
    private var backdropNeedsRootSaveLayer: Boolean = false
    private var layerSaves: IntArray = IntArray(4)

    fun setBorder(
        btPx: Float,
        brPx: Float,
        bbPx: Float,
        blPx: Float,
        cTop: Int,
        cRight: Int,
        cBottom: Int,
        cLeft: Int,
    ) {
        if (borderTopPx != btPx || borderRightPx != brPx || borderBottomPx != bbPx || borderLeftPx != blPx ||
            borderColorTop != cTop || borderColorRight != cRight || borderColorBottom != cBottom ||
            borderColorLeft != cLeft
        ) {
            borderTopPx = btPx
            borderRightPx = brPx
            borderBottomPx = bbPx
            borderLeftPx = blPx
            borderColorTop = cTop
            borderColorRight = cRight
            borderColorBottom = cBottom
            borderColorLeft = cLeft
            invalidate()
        }
    }

    fun setBorderPatterns(patterns: Int) {
        if (!BORDER_PATTERNS) return
        if (borderStrokePaint.patterns != patterns) invalidate()
        borderStrokePaint.patterns = patterns
    }

    fun setBackdropLayers(
        layers: List<NativeViewProjection.BackdropLayer>,
        density: Float,
        needsRootSaveLayer: Boolean = false,
        finalCutouts: List<NativeViewProjection.BackdropLayer> = emptyList(),
    ) {
        val same = backdropDensity == density &&
            backdropNeedsRootSaveLayer == needsRootSaveLayer &&
            backdropLayers.size == layers.size &&
            backdropFinalCutouts.size == finalCutouts.size &&
            layers.indices.all { backdropLayers[it].sameAs(layers[it]) } &&
            finalCutouts.indices.all { backdropFinalCutouts[it].sameAs(finalCutouts[it]) }
        if (!same) {
            backdropLayers = layers
            backdropFinalCutouts = finalCutouts
            backdropDensity = density
            backdropNeedsRootSaveLayer = needsRootSaveLayer
            invalidate()
        }
    }

    var contentAlpha: Float = 1f
        set(value) {
            if (field != value) {
                field = value
                invalidate()
            }
        }
    private var childDown: MotionEvent? = null
        set(value) {
            field?.recycle()
            field = value
        }
    private var childDisallowedIntercept: Boolean = false
    private var handedOffToCanvas: Boolean = false
    private var downRawX: Float = 0f
    private var downRawY: Float = 0f
    private var downTimeMs: Long = 0L
    private val touchSlopPx: Float = ViewConfiguration.get(context).scaledTouchSlop.toFloat()

    /** [radii] holds x and y of each corner, clockwise from the top left. Null is a square box. */
    fun applyCornerRadiiPx(radii: FloatArray?) {
        val uniform = radii?.first()?.takeIf { first -> radii.all { it == first } }
        if (uniform != null) {
            outlineProvider = object : ViewOutlineProvider() {
                override fun getOutline(view: View, outline: Outline) {
                    outline.setRoundRect(0, 0, view.width, view.height, uniform)
                }
            }
        } else {
            outlineProvider = ViewOutlineProvider.BACKGROUND
        }
        clipToOutline = uniform != null
        // Android Outline.setPath does not clip under clipToOutline (canClip() == false);
        // clip corners that differ via Path in dispatchDraw on all APIs.
        setCornerRadiiPx(radii, drawViaPath = radii != null && uniform == null)
    }

    fun setCornerRadiiPx(radii: FloatArray?, drawViaPath: Boolean) {
        cornerRadiiPx = radii
        clipCornerViaPath = drawViaPath
        rebuildCornerClipPath(width, height)
        invalidate()
    }

    private fun rebuildCornerClipPath(w: Int, h: Int) {
        cornerClipPath.reset()
        val radii = cornerRadiiPx
        if (clipCornerViaPath && radii != null && w > 0 && h > 0) {
            cornerClipPath.addRoundRect(0f, 0f, w.toFloat(), h.toFloat(), radii, Path.Direction.CW)
        }
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        if (clipCornerViaPath) rebuildCornerClipPath(w, h)
    }

    fun setClipQuadPx(quad: FloatArray?) {
        clipQuadPx = quad
        clipPath.reset()
        if (quad != null && quad.size >= 6 && quad.size % 2 == 0) {
            clipPath.moveTo(quad[0], quad[1])
            var idx = 2
            while (idx < quad.size) {
                clipPath.lineTo(quad[idx], quad[idx + 1])
                idx += 2
            }
            clipPath.close()
        }
        invalidate()
    }

    override fun requestDisallowInterceptTouchEvent(disallowIntercept: Boolean) {
        childDisallowedIntercept = disallowIntercept
        super.requestDisallowInterceptTouchEvent(disallowIntercept)
    }

    private fun dispatchToMountedChild(
        ev: MotionEvent,
        op: String,
        requireVisible: Boolean = false,
    ): Boolean {
        val child = getChildAt(0) ?: return false
        if (requireVisible && child.visibility != VISIBLE) return false
        val left = child.left
        val top = child.top
        val mat = child.matrix
        val needsTransform = left != 0 || top != 0 || !mat.isIdentity
        val targetEv = if (needsTransform) {
            MotionEvent.obtain(ev).also { mapped ->
                if (left != 0 || top != 0) mapped.offsetLocation(-left.toFloat(), -top.toFloat())
                if (!mat.isIdentity) {
                    childInvMatrix.reset()
                    if (mat.invert(childInvMatrix)) mapped.transform(childInvMatrix)
                }
            }
        } else {
            ev
        }
        return try {
            child.dispatchTouchEvent(targetEv)
        } catch (t: Throwable) {
            childDown = null
            childDisallowedIntercept = false
            android.util.Log.w(
                "Exact",
                ExactNativeViewHost.formatNativeViewErrorLog(logTag.ifEmpty { "native-view" }, op, t),
            )
            false
        } finally {
            if (targetEv !== ev) targetEv.recycle()
        }
    }

    fun cancelActiveTouch() {
        handoff?.cancel()
        val cancel = MotionEvent.obtain(childDown ?: return)
        childDown = null
        childDisallowedIntercept = false
        try {
            cancel.action = MotionEvent.ACTION_CANCEL
            dispatchToMountedChild(cancel, "cancelTouch")
        } finally {
            cancel.recycle()
        }
    }

    fun cancelHandedOffTouch() {
        if (!handedOffToCanvas) return
        handedOffToCanvas = false
        childDisallowedIntercept = false
        val forward = forwardTouchToCanvas ?: return
        val now = SystemClock.uptimeMillis()
        val cancel = MotionEvent.obtain(downTimeMs, now, MotionEvent.ACTION_CANCEL, downRawX, downRawY, 0)
        try {
            forward(cancel)
        } finally {
            cancel.recycle()
        }
    }

    override fun onDetachedFromWindow() {
        cancelActiveTouch()
        cancelHandedOffTouch()
        super.onDetachedFromWindow()
    }

    override fun onRequestSendAccessibilityEvent(child: View, event: AccessibilityEvent): Boolean {
        onAccessibilityReconcile?.invoke()
        return super.onRequestSendAccessibilityEvent(child, event)
    }

    override fun addChildrenForAccessibility(outChildren: ArrayList<View>) {
        onAccessibilityReconcile?.invoke()
        super.addChildrenForAccessibility(outChildren)
    }

    internal fun pointOutsideClip(x: Float, y: Float): Boolean {
        val radii = cornerRadiiPx
        val w = if (width > 0) width.toFloat() else syncedWidthPx.toFloat()
        val h = if (height > 0) height.toFloat() else syncedHeightPx.toFloat()
        if (radii != null && w > 0f && h > 0f &&
            pointOutsideRoundedRect(x, y, w, h, radii)
        ) {
            return true
        }
        val quad = clipQuadPx
        if (quad != null) return !pointInClipQuad(x, y, quad)
        val clip = touchClipRect ?: return false
        return x < clip.left || x >= clip.right || y < clip.top || y >= clip.bottom
    }

    private fun fillContainerShape(canvas: Canvas, color: Int) {
        bgPaint.color = color
        bgRect.set(0f, 0f, width.toFloat(), height.toFloat())
        val radii = cornerRadiiPx
        if (radii != null) {
            bgPath.reset()
            bgPath.addRoundRect(bgRect, radii, Path.Direction.CW)
            canvas.drawPath(bgPath, bgPaint)
        } else {
            canvas.drawRect(bgRect, bgPaint)
        }
    }

    private fun drawLayerShape(
        canvas: Canvas,
        layer: NativeViewProjection.BackdropLayer,
        paint: Paint,
    ) {
        val clipOutSave = if (layer.clipOut.isNotEmpty()) {
            clearClipScratch.clipOutAll(canvas, layer.clipOut, backdropDensity, width.toFloat(), height.toFloat())
        } else {
            -1
        }
        try {
            if (layer.fullCoverage) {
                bgRect.set(0f, 0f, width.toFloat(), height.toFloat())
                val radii = cornerRadiiPx
                if (radii != null) {
                    bgPath.reset()
                    bgPath.addRoundRect(bgRect, radii, Path.Direction.CW)
                    canvas.drawPath(bgPath, paint)
                } else {
                    canvas.drawRect(bgRect, paint)
                }
                return
            }
            val d = backdropDensity
            val containerRadii = cornerRadiiPx
            val clipRect = layer.clipRectDp
            val hasClipRect = clipRect != null && clipRect.size >= 4
            val outerSave = if ((containerRadii != null && !clipCornerViaPath) || hasClipRect || layer.relMatrix != null) {
                canvas.save()
            } else {
                -1
            }
            if (containerRadii != null && !clipCornerViaPath) {
                bgRect.set(0f, 0f, width.toFloat(), height.toFloat())
                bgPath.reset()
                bgPath.addRoundRect(bgRect, containerRadii, Path.Direction.CW)
                canvas.clipPath(bgPath)
            }
            if (clipRect != null && clipRect.size >= 4) {
                canvas.clipRect(clipRect[0] * d, clipRect[1] * d, clipRect[2] * d, clipRect[3] * d)
            }
            val rm = layer.relMatrix
            if (rm != null && rm.size >= 9) {
                for (k in 0 until 9) layerMatrixVals[k] = rm[k]
                layerMatrixVals[Matrix.MTRANS_X] *= d
                layerMatrixVals[Matrix.MTRANS_Y] *= d
                layerMatrix.setValues(layerMatrixVals)
                canvas.concat(layerMatrix)
            }
            bgRect.set(layer.leftDp * d, layer.topDp * d, layer.rightDp * d, layer.bottomDp * d)
            val lRadii = layer.radiiDp
            if (lRadii != null && lRadii.size == 8) {
                for (k in 0 until 8) layerRadiiPx[k] = lRadii[k] * d
                bgPath.reset()
                bgPath.addRoundRect(bgRect, layerRadiiPx, Path.Direction.CW)
                canvas.drawPath(bgPath, paint)
            } else {
                canvas.drawRect(bgRect, paint)
            }
            if (outerSave >= 0) canvas.restoreToCount(outerSave)
        } finally {
            if (clipOutSave >= 0) canvas.restoreToCount(clipOutSave)
        }
    }

    private fun drawContainerBorders(canvas: Canvas) {
        drawBoxBorders(
            canvas = canvas,
            wPx = width.toFloat(),
            hPx = height.toFloat(),
            bt = borderTopPx,
            br = borderRightPx,
            bb = borderBottomPx,
            bl = borderLeftPx,
            cTop = borderColorTop,
            cRight = borderColorRight,
            cBottom = borderColorBottom,
            cLeft = borderColorLeft,
            radii = cornerRadiiPx?.copyInto(layerRadiiPx),
            path = bgPath,
            strokePaint = borderStrokePaint,
            fillPaint = bgPaint,
        )
    }

    private fun drawBackdropFill(canvas: Canvas, layer: NativeViewProjection.BackdropLayer) {
        layer.drawFills(bgPaint, backdropDensity) { drawLayerShape(canvas, layer, bgPaint) }
    }

    private fun drawBackdropGroupChildren(
        canvas: Canvas,
        children: List<NativeViewProjection.BackdropLayer>,
    ) {
        for (child in children) {
            if (child.groupChildren.isNotEmpty()) {
                @Suppress("DEPRECATION")
                val gs = canvas.saveLayerAlpha(
                    0f, 0f, width.toFloat(), height.toFloat(),
                    (child.alpha * 255f).roundToInt().coerceIn(0, 255),
                )
                drawBackdropGroupChildren(canvas, child.groupChildren)
                canvas.restoreToCount(gs)
            } else if (child.isClear) {
                drawLayerShape(canvas, child, cutoutPaint)
            } else {
                drawBackdropFill(canvas, child)
            }
        }
    }

    /** Draw the view and its border, without the page's backgrounds behind them. */
    fun drawContent(canvas: Canvas) {
        val hasSize = width > 0 && height > 0
        if (hasSize && (bgColor ushr 24) != 0) fillContainerShape(canvas, bgColor)
        super.dispatchDraw(canvas)
        if (hasSize) drawContainerBorders(canvas)
    }

    override fun dispatchDraw(canvas: Canvas) {
        val hasQuad = clipQuadPx != null
        val hasCorner = clipCornerViaPath && cornerRadiiPx != null
        val layers = backdropLayers
        val layerCount = layers.size
        val hasSize = width > 0 && height > 0
        val save = if (hasQuad || hasCorner) canvas.save() else -1
        if (hasQuad) canvas.clipPath(clipPath)
        if (hasCorner) canvas.clipPath(cornerClipPath)
        val rootSave = if (hasSize && (backdropNeedsRootSaveLayer || backdropFinalCutouts.isNotEmpty())) {
            canvas.saveLayer(0f, 0f, width.toFloat(), height.toFloat(), null)
        } else {
            -1
        }
        var openedLayers = 0
        if (hasSize && layerCount > 0) {
            if (layerSaves.size < layerCount) {
                layerSaves = IntArray(layerCount)
            }
            for (i in 0 until layerCount) {
                val layer = layers[i]
                if (layer.groupChildren.isNotEmpty()) {
                    @Suppress("DEPRECATION")
                    val gs = canvas.saveLayerAlpha(
                        0f, 0f, width.toFloat(), height.toFloat(),
                        (layer.alpha * 255f).roundToInt().coerceIn(0, 255),
                    )
                    drawBackdropGroupChildren(canvas, layer.groupChildren)
                    canvas.restoreToCount(gs)
                } else if (layer.isClear) {
                    drawLayerShape(canvas, layer, cutoutPaint)
                } else {
                    if (layer.alpha < 0.999f) {
                        @Suppress("DEPRECATION")
                        layerSaves[openedLayers] = canvas.saveLayerAlpha(
                            0f, 0f, width.toFloat(), height.toFloat(),
                            (layer.alpha * 255f).roundToInt().coerceIn(0, 255),
                        )
                        openedLayers++
                    }
                    drawBackdropFill(canvas, layer)
                }
            }
        }
        val alphaSave = if (hasSize && layerCount > 0 && contentAlpha < 0.999f) {
            @Suppress("DEPRECATION")
            canvas.saveLayerAlpha(
                0f, 0f, width.toFloat(), height.toFloat(),
                (contentAlpha * 255f).roundToInt().coerceIn(0, 255),
            )
        } else {
            -1
        }
        drawContent(canvas)
        if (alphaSave >= 0) canvas.restoreToCount(alphaSave)
        for (k in openedLayers - 1 downTo 0) {
            canvas.restoreToCount(layerSaves[k])
        }
        if (hasSize && backdropFinalCutouts.isNotEmpty()) {
            for (c in backdropFinalCutouts) {
                drawLayerShape(canvas, c, cutoutPaint)
            }
        }
        if (rootSave >= 0) canvas.restoreToCount(rootSave)
        if (save >= 0) canvas.restoreToCount(save)
    }

    override fun dispatchTouchEvent(ev: MotionEvent): Boolean {
        if (!onFilterTouchEventForSecurity(ev)) {
            cancelActiveTouch()
            cancelHandedOffTouch()
            return false
        }
        val action = ev.actionMasked
        if (action == MotionEvent.ACTION_CANCEL) {
            handoff?.cancel()
            val wasActive = childDown != null
            childDown = null
            childDisallowedIntercept = false
            if (handedOffToCanvas) {
                handedOffToCanvas = false
                return forwardTouchToCanvas?.invoke(ev) ?: false
            }
            return if (wasActive) dispatchToMountedChild(ev, "cancelTouch") else false
        }
        if (action == MotionEvent.ACTION_DOWN && handedOffToCanvas) {
            cancelHandedOffTouch()
        }
        // Finish an already-handed-off ancestor scroll stream even if the native child scrolled
        // offscreen and hideBinding() set blockInteraction = true mid-drag.
        if (handedOffToCanvas) {
            val res = forwardTouchToCanvas?.invoke(ev) ?: false
            if (action == MotionEvent.ACTION_UP) {
                handedOffToCanvas = false
                childDisallowedIntercept = false
            }
            return res
        }
        if (blockInteraction || blockPointer) {
            cancelActiveTouch()
            return false
        }
        if (action == MotionEvent.ACTION_DOWN) {
            cancelActiveTouch()
            if (pointOutsideClip(ev.x, ev.y)) return false
            childDisallowedIntercept = false
            handedOffToCanvas = false
            downRawX = ev.rawX
            downRawY = ev.rawY
            downTimeMs = ev.downTime
            handoff?.begin(ev)
            // A split DOWN can have a nonzero pointer id and start after downTime.
            childDown = MotionEvent.obtain(ev)
            if (dispatchToMountedChild(ev, "touch", requireVisible = true)) return true
            childDown = null
            val forward = forwardTouchToCanvas
            if (forward != null && handoff?.current() != false) {
                handedOffToCanvas = true
                val accepted = forward(ev)
                handoff?.cancel()
                if (!accepted) handedOffToCanvas = false
                return accepted
            }
            return false
        }
        val down = childDown ?: return false
        if (action == MotionEvent.ACTION_POINTER_DOWN) handoff?.cancel()
        if (action == MotionEvent.ACTION_MOVE && !childDisallowedIntercept) {
            val dx = ev.rawX - down.rawX
            val dy = ev.rawY - down.rawY
            if (!ExactCanvasView.exceededTouchSlop(dx, dy, touchSlopPx)) return dispatchToMountedChild(ev, "touch")
            val axes = handoff?.axes(dx, dy) ?: 0
            val forward = forwardTouchToCanvas
            val pan = LAYOUT_PANS && axes == HANDOFF_PAN
            if (forward != null && (pan || shouldHandoffToAncestorScroll(axes, dx, dy, touchSlopPx, false))) {
                // A native drag can claim the deciding MOVE by disallowing interception.
                val handled = pan && dispatchToMountedChild(ev, "touch")
                if (pan && (childDisallowedIntercept || childDown !== down || handoff?.axes(dx, dy) != axes)) return handled
                val accepted = try {
                    forward(down)
                } catch (error: Throwable) {
                    cancelActiveTouch()
                    throw error
                }
                if (accepted) {
                    handedOffToCanvas = true
                    cancelActiveTouch()
                    return forward(ev)
                }
                if (pan) return handled
            }
        }
        if (action == MotionEvent.ACTION_UP) {
            handoff?.cancel()
            childDown = null
            childDisallowedIntercept = false
        }
        return dispatchToMountedChild(ev, "touch")
    }

    private fun allowTouchExploreHover(ev: MotionEvent): Boolean {
        val action = ev.actionMasked
        if (action == MotionEvent.ACTION_HOVER_EXIT) return true
        if (action != MotionEvent.ACTION_HOVER_ENTER && action != MotionEvent.ACTION_HOVER_MOVE) {
            return false
        }
        return allowExploreHoverWhenDisabled && ev.isFromSource(InputDevice.SOURCE_TOUCHSCREEN)
    }

    override fun onInterceptHoverEvent(event: MotionEvent): Boolean {
        if (interceptHoverForDisabledProxy && allowTouchExploreHover(event)) return true
        if (blockInteraction && !allowTouchExploreHover(event)) return true
        return super.onInterceptHoverEvent(event)
    }

    override fun dispatchHoverEvent(ev: MotionEvent): Boolean {
        val action = ev.actionMasked
        if (action == MotionEvent.ACTION_HOVER_EXIT) {
            return super.dispatchHoverEvent(ev)
        }
        val isTouchExplore = (action == MotionEvent.ACTION_HOVER_ENTER || action == MotionEvent.ACTION_HOVER_MOVE) &&
            ev.isFromSource(InputDevice.SOURCE_TOUCHSCREEN)
        if (isTouchExplore && hideAccessibilityHover) return false
        if (blockPointer) return false
        if (blockInteraction && !allowTouchExploreHover(ev)) return false
        if (pointOutsideClip(ev.x, ev.y)) return false
        if (isTouchExplore && allowExploreHoverWhenDisabled) {
            onAccessibilityReconcile?.invoke()
        }
        val handled = super.dispatchHoverEvent(ev)
        if (isTouchExplore) {
            // Consume accepted in-clip Explore-by-Touch enter/move so rootLayout does not leak
            // hover to lower-Z siblings behind this native view.
            return true
        }
        return handled
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (blockInteraction) return false
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(ev: MotionEvent): Boolean {
        val action = ev.actionMasked
        if (action == MotionEvent.ACTION_HOVER_EXIT) {
            return super.dispatchGenericMotionEvent(ev)
        }
        val isTouchExplore = (action == MotionEvent.ACTION_HOVER_ENTER || action == MotionEvent.ACTION_HOVER_MOVE) &&
            ev.isFromSource(InputDevice.SOURCE_TOUCHSCREEN)
        if (isTouchExplore && hideAccessibilityHover) return false
        if (blockPointer) return false
        if (blockInteraction && !allowTouchExploreHover(ev)) return false
        if (ev.isFromSource(InputDevice.SOURCE_CLASS_POINTER) && pointOutsideClip(ev.x, ev.y)) return false
        val handled = super.dispatchGenericMotionEvent(ev)
        if (isTouchExplore) return true
        return handled || action == MotionEvent.ACTION_SCROLL && forwardTouchToCanvas?.invoke(ev) == true
    }
}
