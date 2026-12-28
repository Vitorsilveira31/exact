package exact.android

import android.graphics.Canvas
import android.os.SystemClock
import kotlin.math.roundToInt

internal fun ExactCanvasView.drawNodeBody(
    canvas: Canvas,
    node: SceneNode,
    wPx: Float,
    hPx: Float,
    childrenCanCache: Boolean,
    childCacheDepth: Int = 0,
    clipLeftDp: Float = Float.NEGATIVE_INFINITY,
    clipRightDp: Float = Float.POSITIVE_INFINITY,
    clipTopDp: Float = Float.NEGATIVE_INFINITY,
    clipBottomDp: Float = Float.POSITIVE_INFINITY,
    hasVideoDescendant: Boolean = videoAncestorCheck?.invoke(node.id) == true,
    suppressVideoPunch: Boolean = false,
) {
    if (UNIFORM && scene.uniform.body(this, canvas, node)) return
    if (canvas.isSharePicture && (node.kind == KIND_FIELD || node.kind == KIND_VIDEO || node.kind == KIND_FRAME ||
            node.kind == KIND_NATIVE_VIEW || NATIVE_CONTROLS && node.nativeControl)) {
        canvas.missingShareContent(wPx, hPx)
        return
    }
    // Overlays apply their own opacity. Clear the enclosing canvas before the alpha
    // layer so opaque pixels behind the layer cannot hide a mounted overlay.
    val stacked = isStackedVideo(node)
    val poster = if (VIDEO_POSTER) poster(node, wPx, hPx) else null
    val drawn = stacked || poster != null
    val isOverlayLeaf = (node.kind == KIND_VIDEO && !drawn) || (WEB_FRAMES && node.kind == KIND_FRAME) || (nativeViewsEnabled && node.kind == KIND_NATIVE_VIEW)
    val hasNativeViewDescendant = nativeViewsEnabled && nativeViewAncestorCheck?.invoke(node.id) == true
    val opacity = if (EXIT_MOTION && scene.exits.records(node)) 1f else if (NODE_TRANSFORMS) gestureTransform(node.id).opacityOr(node.opacity) else node.opacity
    val alphaSave = if (opacity < 0.999f && !isOverlayLeaf && !scene.backdrops.holds(scene, node.id)) {
        if (!suppressVideoPunch) punchBeforeLayer(canvas, node, wPx, hPx, hasVideoDescendant, hasNativeViewDescendant)
        if (opacity <= 0f) return
        primitives.saveLayer(canvas, scene, node, wPx, hPx, opacity)
    } else {
        -1
    }

    val hasRadius = node.radiusTL > 0f || node.radiusTR > 0f || node.radiusBR > 0f || node.radiusBL > 0f
    val shouldPunch = !suppressVideoPunch && wPx > 0f && hPx > 0f &&
        (((node.kind == KIND_VIDEO && !drawn || (WEB_FRAMES && node.kind == KIND_FRAME)) && renderRootOverride == 0) ||
            (nativeViewsEnabled && node.kind == KIND_NATIVE_VIEW))
    if (EXACT_BACKDROP_BLUR_ENABLED && primitives.drawBackdropBlur(canvas, scene, node, wPx, hPx, hasRadius)) return
    if (BOX_SHADOWS) scene.drawShadow(canvas, primitives, node, wPx, hPx, if (isOverlayLeaf) gestures else null)
    if (shouldPunch) {
        punchVideoShape(canvas, node, wPx, hPx)
    } else if ((node.bgColor != 0 || (EXACT_GRADIENTS_ENABLED && scene.gradients.hasGradient(node.id))) && wPx > 0f && hPx > 0f && !isOccludedByOpaqueChild(node, hasRadius)) {
        primitives.drawBackground(canvas, scene, node, wPx, hPx, hasRadius)
    }
    // An overlay hides an inset shadow, as it hides the background.
    if (BOX_SHADOWS && !isOverlayLeaf) scene.drawShadow(canvas, primitives, node, wPx, hPx, null, inset = true)

    if (APP_SURFACES && hasSurface(node) && !recordsPage) {
        val corners = if (hasRadius) primitives.roundPath(node, wPx, hPx) else null
        drawSurface(node, canvas, wPx, hPx, corners)
    } else if (stacked && !recordsPage) {
        val save = canvas.save()
        // The view takes its next frame only when it is drawn, also while the poster hides it.
        if (poster != null) {
            canvas.clipRect(0f, 0f, 0f, 0f)
        } else if (hasRadius) {
            canvas.clipPath(primitives.roundPath(node, wPx, hPx))
        }
        videoPaint?.stacked?.invoke(node, canvas, wPx, hPx)
        canvas.restoreToCount(save)
    } else if (PROGRESS && node.kind == KIND_PROGRESS && wPx > 0f && hPx > 0f) {
        val spin = !node.isAxValued && android.animation.ValueAnimator.areAnimatorsEnabled()
        canvas.drawProgress(node, wPx, hPx, density, primitives.fillPaint, if (spin) SystemClock.uptimeMillis() else 0L)
    } else if (TOGGLES && node.isToggle && wPx > 0f && hPx > 0f) {
        canvas.drawToggle(scene, node, wPx, hPx, primitives.fillPaint)
    } else if (SLIDERS && node.kind == KIND_RANGE && wPx > 0f && hPx > 0f) {
        canvas.drawSlider(scene, node, wPx, hPx, density, primitives.fillPaint)
    } else if (node.kind == KIND_IMAGE && node.imageUrl.isNotEmpty() && wPx > 0f && hPx > 0f) {
        if (node.imageUrl.startsWith("exact-vec:")) {
            primitives.drawSymbol(canvas, node, wPx, hPx, symbols, ink())
        } else {
            drawImage(canvas, node, wPx, hPx, hasRadius)
        }
    }

    if (VIDEO_POSTER && node.kind == KIND_VIDEO) drawPoster(canvas, node, poster, wPx, hPx, hasRadius)
    if (node.kind == KIND_SVG && wPx > 0f && hPx > 0f) vectors.draw(canvas, node.id, wPx, hPx, density, ink(false), ink(true))
    if (node.kind == KIND_BUTTON && wPx > 0f && hPx > 0f) {
        primitives.drawButtonCaption(canvas, scene, node, wPx, hPx, symbols, ink())
    }
    if (node.kind == KIND_TEXT && wPx > 0f) {
        canvas.drawLabel(node, density, wPx, hPx, clip = {
            primitives.clipChildren(canvas, node, wPx, hPx, hasRadius)
        }, overflows = {
            if (INLINE_ATOMS) layAtoms(node, it)
            primitives.overflows(scene, node, it, ink())
        }, drawGlyphs = {
            scene.tier2.draw(canvas, scene, node, density, isDarkMode, this)
        }) { textWidth ->
            when {
                INLINE_PARAGRAPHS && node.children.isNotEmpty() -> primitives.drawParagraph(canvas, scene, node, textWidth, ink(), this)
                node.text.isNotEmpty() -> {
                    if (INLINE_ATOMS) layAtoms(node, textWidth)
                    if (!TEXT_SELECTION || !INLINE_ATOMS || !drawSelectedPills(canvas, node)) {
                        if (TEXT_SELECTION) scene.drawHighlight(this, canvas, node, shaped = false)
                        primitives.drawTextFast(canvas, node, textWidth, ink(), scene)
                    }
                }
            }
        }
    }

    if (EXIT_MOTION && node.isEditable && scene.exits.recording) scene.exits.drawField(fieldHost, canvas, node)
    if (node.isScrollable) {
        // Clip the stretched viewport on the parent canvas so its corners stay fixed.
        val clipSave = if (hasRadius && (node.clipEnabled || EXIT_MOTION && scene.exits.cuts(node))) {
            canvas.save().also { primitives.clipChildren(canvas, node, wPx, hPx, hasRadius) }
        } else -1
        // A box inside the list is recorded unstretched, as the stretch moves its blur with it.
        val still = node.id != activeScrollId || (scene.backdrops.recording && scene.backdrops.blocksCache(node.id))
        val pastX = node.clipPastX * density
        val pastY = node.clipPastY * density
        val more = edges.draw(canvas, if (still) 0 else node.id, wPx, hPx, pastX, pastY) { target ->
            val scSave = target.save()
            target.clipRect(-pastX, -pastY, wPx + pastX, hPx + pastY)
            val scrollX = node.scrollX
            val scrollY = scene.shownScrollY(node)
            target.translate(-(scrollX * density).roundToInt().toFloat(), -(scrollY * density).roundToInt().toFloat())
            val margin = if (BOX_SHADOWS) maxOf(64f, scene.shadowOutset) else 64f
            val visLeft = scrollX - margin
            val visRight = scrollX + node.shownWidth + margin
            val visTop = scrollY - margin
            val visBottom = scrollY + hPx / density + margin
            drawChildren(
                target, node.children, canCache = !node.zooms && !(EXIT_MOTION && scene.exits.recording), cacheDepth = 0,
                clipLeftDp = visLeft, clipRightDp = visRight,
                clipTopDp = visTop, clipBottomDp = visBottom,
                suppressVideoPunch = suppressVideoPunch, skipCovered = true,
            )
            if (scene.editableIds.isNotEmpty() && !scene.backdrops.stopped && !recordsPage &&
                !(EXIT_MOTION && scene.exits.recording) && !target.isSharePicture) {
                (parent as? FieldScrollLayout)?.drawFields(target, node.id)
            }
            if (EXIT_MOTION) scene.exits.draw(scene, target, node.id, primitives)
            target.restoreToCount(scSave)
        }
        if (PULL_REFRESH && !scene.backdrops.stopped && scene.drawRefresh(this, canvas, node, wPx, hPx)) postInvalidateOnAnimation()
        if (clipSave >= 0) canvas.restoreToCount(clipSave)
        if (more) postInvalidateOnAnimation()
    } else if ((node.children.isNotEmpty() || EXIT_MOTION && scene.exits.holds(node.id)) && node.kind != KIND_SVG) {
        val clipSave = if (node.clipEnabled || EXIT_MOTION && scene.exits.cuts(node)) {
            canvas.save().also { primitives.clipChildren(canvas, node, wPx, hPx, hasRadius) }
        } else -1
        drawChildren(
            canvas, node.children, canCache = childrenCanCache, cacheDepth = childCacheDepth,
            clipLeftDp = clipLeftDp, clipRightDp = clipRightDp,
            clipTopDp = clipTopDp, clipBottomDp = clipBottomDp,
            suppressVideoPunch = suppressVideoPunch, skipCovered = false,
        )
        if (EXIT_MOTION) scene.exits.draw(scene, canvas, node.id, primitives)
        if (clipSave >= 0) canvas.restoreToCount(clipSave)
    }

    if ((!nativeViewsEnabled || node.kind != KIND_NATIVE_VIEW) && !scene.backdrops.stopped) {
        if (BORDER_PATTERNS) primitives.strokePaint.patterns = scene.borderPattern(node)
        val shown = if (isOverlayLeaf) gestureTransform(node.id).drawnOpacity(node.opacity) else 1f
        primitives.drawBorders(canvas, node, wPx, hPx, hasRadius, shown)
    }
    if (NATIVE_CONTROLS) buttons?.draw(canvas, node, wPx, hPx)

    if (alphaSave >= 0) canvas.restoreToCount(alphaSave)
}
