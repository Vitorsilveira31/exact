package exact.android

import android.graphics.Matrix
import android.graphics.Rect
import kotlin.math.roundToInt

internal fun SceneState.hasOpaqueBackground(node: SceneNode, threshold: Int): Boolean {
    val color = if (MATERIAL_BACKDROPS) node.paintedBackground else node.bgColor
    return color ushr 24 >= threshold || (EXACT_GRADIENTS_ENABLED && gradients.isOpaque(node.id))
}

internal fun GestureController.TransformState?.occlusionAlpha(node: SceneNode, forAccessibility: Boolean): Float =
    if (forAccessibility) node.foundOpacity(this) else drawnOpacity(node.opacity)

/** A scroll [offset] in dp, moved to the whole pixel where the canvas draws it. Without a [density] it stays. */
internal fun wholePixels(offset: Float, density: Float): Float =
    if (EXACT_HOLES_ENABLED && density > 0f) (offset * density).roundToInt() / density else offset

/**
 * The whole pixels of the window where a video or a web page lies. The canvas draws the box of an
 * [upright] one from the same pixels, [dx] and [dy] from its place in the layout, and rounds each
 * edge as it does for other boxes. That box can be a pixel smaller than the view, which keeps its
 * size, so that a moving page is not laid out again.
 */
internal class MediaPlace(
    val upright: Boolean,
    val left: Int,
    val top: Int,
    val width: Int,
    val height: Int,
    val dx: Float,
    val dy: Float,
    val boxWidth: Int,
    val boxHeight: Int,
    /** What its box and the boxes around it leave of the view, from the view's corner, or null for all of it. */
    val clip: Rect?,
)

/**
 * Whether a later opaque sibling of [id] or of one of its ancestors (or an opaque node
 * within four levels of one) covers the rectangle `[l, t, r, b]` in view dp: a pushed
 * route or a modal drawn over it. Split columns of one outlet never cover each other.
 * Native fields, native views, video overlays, and the accessibility tree share this rule.
 */
internal fun SceneState.coveredByLaterSibling(
    id: Int,
    l: Float,
    t: Float,
    r: Float,
    b: Float,
    transformFor: (Int) -> GestureController.TransformState? = { null },
    viewHeightDp: Float = 0f,
    rootOverride: Int = 0,
    // Inert content still paints over a video, but cannot take accessibility focus.
    forAccessibility: Boolean = false,
    // Underlay hosts that punch holes through the canvas require alpha == 255, opacity >= 1, and
    // zero corner radii before hiding a binding so rounded or translucent overlays never clip pixels.
    strictOpaqueUnrounded: Boolean = false,
    // Interactive underlays skip `pointer-events: none` covers so touches still reach the binding
    // while `ExactCanvasView` paints the opaque overlay above the punch-hole.
    requirePointerOpaque: Boolean = false,
    hiddenReorderRowId: Int = 0,
    density: Float = 0f,
    covers: AccessibilityOcclusion? = null,
): Boolean = coveredByLaterSiblingWithScanner(
    id = id,
    l = l,
    t = t,
    r = r,
    b = b,
    transformFor = transformFor,
    viewHeightDp = viewHeightDp,
    rootOverride = rootOverride,
    forAccessibility = forAccessibility,
    strictOpaqueUnrounded = strictOpaqueUnrounded,
    requirePointerOpaque = requirePointerOpaque,
    hiddenReorderRowId = hiddenReorderRowId,
    initialScratchInv = covers?.inverse,
    initialScratchPts = covers?.points,
    visitCounter = null,
    density = density,
    covers = covers,
    scanLater = null,
)

/** Within one accessibility pass, skip sibling trees that cannot hide any control. */
internal class AccessibilityOcclusion(
    private val height: Float,
    val transformFor: (Int) -> GestureController.TransformState?,
) {
    val chain = IntArray(MAX_SCENE_DEPTH)
    val matrices = arrayOfNulls<Matrix>(5)
    val parent = Matrix()
    val inverse = Matrix()
    val points = FloatArray(8)
    private val bySiblings = HashMap<IntArray, IntArray>()

    // Only a translation puts the sibling in viewport coordinates by addition.
    // A child can paint outside that box. Follow plain translations down to it.
    // At the depth limit, leave unexplored children to the full check.
    private fun SceneState.mightCover(id: Int, depth: Int, top: Float): Boolean {
        val node = nodeById(id) ?: return false
        val solid = hasOpaqueBackground(node, OPAQUE_ALPHA_THRESHOLD)
        if (!solid && node.children.isEmpty()) return false
        val y = if (top.isFinite() && transformFor(id) == null) {
            top + (node.shownY + transforms.dy(node))
        } else Float.NaN
        // Keep the same tolerance as the local-box check below.
        if (solid && !(height - y < -1f || -y > node.shownHeight + 1f)) return true
        val childTop = if (node.isScrollable) Float.NaN else y
        return node.children.isNotEmpty() && (depth == 0 || node.children.any { mightCover(it, depth - 1, childTop) })
    }

    // next[i] is the first possible cover after sibling i, or the end of the list.
    fun later(scene: SceneState, siblings: IntArray): IntArray = bySiblings.getOrPut(siblings) {
        val m = FloatArray(9)
        parent.getValues(m)
        val upright = m[0] == 1f && m[1] == 0f && m[3] == 0f && m[4] == 1f &&
            m[6] == 0f && m[7] == 0f && m[8] == 1f
        val top = if (upright) m[Matrix.MTRANS_Y] else Float.NaN
        val next = IntArray(siblings.size)
        var candidate = siblings.size
        for (i in siblings.indices.reversed()) {
            next[i] = candidate
            if (scene.mightCover(siblings[i], 8, top)) candidate = i
        }
        next
    }
}

internal fun SceneState.coveredByLaterSiblingWithScanner(
    id: Int,
    l: Float,
    t: Float,
    r: Float,
    b: Float,
    transformFor: (Int) -> GestureController.TransformState?,
    viewHeightDp: Float,
    rootOverride: Int,
    forAccessibility: Boolean,
    strictOpaqueUnrounded: Boolean,
    requirePointerOpaque: Boolean,
    hiddenReorderRowId: Int,
    initialScratchInv: Matrix?,
    initialScratchPts: FloatArray?,
    visitCounter: IntArray?,
    density: Float = 0f,
    covers: AccessibilityOcclusion? = null,
    scanLater: (
        (
            parentKey: Int,
            siblings: IntArray,
            childId: Int,
            parentMatrix: Matrix,
            hasActiveModal: Boolean,
            onCandidate: (Int) -> Boolean,
        ) -> Boolean
    )?,
): Boolean {
    val chain = covers?.chain ?: IntArray(MAX_SCENE_DEPTH)
    var depth = 0
    var at = id
    while (at != 0 && depth < MAX_SCENE_DEPTH) {
        chain[depth++] = at
        if (rootOverride != 0 && at == rootOverride) break
        at = nodes[at]?.parentId ?: return false
    }
    val matrices = covers?.matrices ?: arrayOfNulls<Matrix>(5)
    val parentMatrix = covers?.parent?.apply { reset() } ?: Matrix()
    var scratchInv: Matrix? = initialScratchInv
    var scratchPts: FloatArray? = initialScratchPts
    var parentAlpha = 1f
    val hasActiveModal = hasActiveModalEntry()
    val topIdx = depth - 1
    if (rootOverride != 0) {
        val rootNode = nodes[rootOverride] ?: return false
        if (chain[topIdx] != rootOverride) return false
        val rootColX = columnOf(rootOverride)?.colX ?: 0f
        parentMatrix.preTranslate(
            -rootNode.shownX - rootColX - transforms.dx(rootNode),
            -rootNode.shownY - transforms.dy(rootNode),
        )
    }
    for (i in topIdx downTo 0) {
        val childId = chain[i]
        val parentKey = if (i == topIdx) 0 else chain[i + 1]
        val siblings = if (i == topIdx) {
            if (rootOverride != 0) intArrayOf(rootOverride) else roots
        } else {
            nodes[parentKey]?.children ?: return false
        }
        val myEntry = if (entryByNode.isEmpty()) null else entryByNode[childId]
        fun coversTarget(sib: Int): Boolean {
            val sibEntry = if (myEntry == null) null else entryByNode[sib]
            if (myEntry != null && sibEntry != null &&
                myEntry.modalGroup == 0 && sibEntry.modalGroup == 0 &&
                myEntry.outlet != 0 && myEntry.outlet == sibEntry.outlet &&
                myEntry.column != sibEntry.column
            ) {
                return false
            }
            return subtreeCovers(
                id = sib,
                matrices = matrices,
                parentMatrix = parentMatrix,
                scratchInv = scratchInv ?: Matrix().also { scratchInv = it },
                scratchPts = scratchPts ?: FloatArray(8).also { scratchPts = it },
                parentAlpha = if (EXACT_NATIVE_VIEWS_ENABLED && (strictOpaqueUnrounded || forAccessibility)) 1f else parentAlpha,
                l = l,
                t = t,
                r = r,
                b = b,
                depth = 0,
                nonInertDepth = 0,
                transformFor = transformFor,
                viewHeightDp = viewHeightDp,
                hasActiveModal = hasActiveModal,
                forAccessibility = forAccessibility,
                strictOpaqueUnrounded = strictOpaqueUnrounded,
                requirePointerOpaque = requirePointerOpaque,
                hiddenReorderRowId = hiddenReorderRowId,
                visitCounter = visitCounter,
                density = density,
            )
        }
        if (EXACT_NATIVE_VIEWS_ENABLED && scanLater != null) {
            if (scanLater(parentKey, siblings, childId, parentMatrix, hasActiveModal, ::coversTarget)) return true
        } else {
            val pos = siblings.indexOf(childId)
            // Checking a short tail directly costs less than indexing the whole list.
            val next = if (pos >= 0 && siblings.lastIndex - pos >= 32) covers?.later(this, siblings) else null
            var cursor = pos
            while (cursor >= 0 && cursor < siblings.lastIndex) {
                cursor = next?.get(cursor) ?: cursor + 1
                if (cursor == siblings.size) break
                if (coversTarget(siblings[cursor])) return true
            }
        }
        val cur = nodes[childId] ?: return false
        val gt = transformFor(childId)
        val curH = gt.heightOr(cur.shownHeight)
        // A shared fade leaves siblings covering each other until the whole group is hidden.
        if (gt == null || gt.opacityOverride.isNaN()) {
            parentAlpha *= cur.opacity * (gt?.opacity ?: 1f)
            if (parentAlpha <= 0f) return false
        } else if (cur.opacity <= 0f && gt.opacityOverride <= 0f) return false
        parentMatrix.preTranslate(
            cur.shownX + (columnOf(childId)?.colX ?: 0f) + transforms.dx(cur) + (gt?.tx ?: 0f),
            cur.shownY + transforms.dy(cur) + (gt?.ty ?: 0f),
        )
        if (gt != null) {
            if (gt.rotateDeg != 0f) {
                parentMatrix.preRotate(gt.rotateDeg, cur.shownWidth * 0.5f, curH * 0.5f)
            }
            if (gt.scaled) {
                parentMatrix.preScale(gt.scale, gt.scaleY, cur.shownWidth * 0.5f, curH * 0.5f)
            }
        }
        if (cur.isScrollable) {
            val scrollY = shownScrollY(cur)
            if (cur.scrollX != 0f || scrollY != 0f) parentMatrix.preTranslate(-wholePixels(cur.scrollX, density), -wholePixels(scrollY, density))
        }
    }
    return false
}

private fun rectInsideLocalBox(
    matrix: Matrix,
    scratchInv: Matrix,
    pts: FloatArray,
    minX: Float,
    minY: Float,
    maxX: Float,
    maxY: Float,
    l: Float,
    t: Float,
    r: Float,
    b: Float,
    tol: Float,
): Boolean {
    if (!matrix.invert(scratchInv)) return false
    pts[0] = l
    pts[1] = t
    pts[2] = r
    pts[3] = t
    pts[4] = l
    pts[5] = b
    pts[6] = r
    pts[7] = b
    scratchInv.mapPoints(pts)
    for (idx in 0 until 8 step 2) {
        val lx = pts[idx]
        val ly = pts[idx + 1]
        if (lx < minX - tol || ly < minY - tol || lx > maxX + tol || ly > maxY + tol) {
            return false
        }
    }
    return true
}

private fun SceneState.subtreeCovers(
    id: Int,
    matrices: Array<Matrix?>,
    parentMatrix: Matrix,
    scratchInv: Matrix,
    scratchPts: FloatArray,
    parentAlpha: Float,
    l: Float,
    t: Float,
    r: Float,
    b: Float,
    depth: Int,
    nonInertDepth: Int,
    transformFor: (Int) -> GestureController.TransformState?,
    viewHeightDp: Float,
    hasActiveModal: Boolean,
    forAccessibility: Boolean,
    strictOpaqueUnrounded: Boolean,
    requirePointerOpaque: Boolean,
    hiddenReorderRowId: Int,
    visitCounter: IntArray?,
    density: Float,
): Boolean {
    if (visitCounter != null && visitCounter.isNotEmpty()) visitCounter[0]++
    if (EXACT_NATIVE_VIEWS_ENABLED && hiddenReorderRowId != 0 && id == hiddenReorderRowId) return false
    val n = nodeById(id) ?: return false
    val skipInert = (forAccessibility || requirePointerOpaque) && n.inert
    if (skipInert && !hasActiveModal) return false
    val solid = !skipInert && (!requirePointerOpaque || !n.isPointerNone) && if (strictOpaqueUnrounded) {
        n.kind != KIND_VIDEO &&
            hasOpaqueBackground(n, 255) &&
            n.radiusTL <= 0f &&
            n.radiusTR <= 0f &&
            n.radiusBR <= 0f &&
            n.radiusBL <= 0f
    } else {
        hasOpaqueBackground(n, OPAQUE_ALPHA_THRESHOLD)
    }
    val maxNonInertDepth = if (EXACT_NATIVE_VIEWS_ENABLED && (forAccessibility || strictOpaqueUnrounded)) {
        MAX_SCENE_DEPTH
    } else {
        matrices.lastIndex
    }
    val canDescend = depth < nodes.size && depth < MAX_SCENE_DEPTH && (skipInert || nonInertDepth < maxNonInertDepth)
    if (!solid && (n.children.isEmpty() || !canDescend)) return false
    val gt = transformFor(id)
    if (gt != null && gt.collapsed) return false
    // Even a nearly finished fade still shows the surface underneath.
    if (!forAccessibility && gt != null && gt.opacityOverride < 1f) return false
    val effAlpha = parentAlpha * gt.occlusionAlpha(n, forAccessibility)
    val effH = gt.heightOr(n.shownHeight)
    if ((NATIVE_CONTROLS && n.nativeControl) || n.isCovered || n.isDialogRoot || effAlpha <= 0f) {
        return false
    }
    val hasArea = n.shownWidth > 0f && effH > 0f
    if (!hasArea && (!EXACT_NATIVE_VIEWS_ENABLED || !canDescend || n.children.isEmpty() || n.isScrollable || n.clipEnabled)) {
        return false
    }
    val column = columnOf(id)
    val nodeMatrix = if (depth < matrices.size) {
        matrices[depth]?.apply { set(parentMatrix) }
            ?: Matrix(parentMatrix).also { matrices[depth] = it }
    } else {
        Matrix(parentMatrix)
    }
    nodeMatrix.preTranslate(
        n.shownX + (column?.colX ?: 0f) + transforms.dx(n) + (gt?.tx ?: 0f),
        n.shownY + transforms.dy(n) + (gt?.ty ?: 0f),
    )
    if (gt != null) {
        if (gt.rotateDeg != 0f) {
            nodeMatrix.preRotate(gt.rotateDeg, n.shownWidth * 0.5f, effH * 0.5f)
        }
        if (gt.scaled) {
            nodeMatrix.preScale(gt.scale, gt.scaleY, n.shownWidth * 0.5f, effH * 0.5f)
        }
    }
    if (column != null && !rectInsideLocalBox(
            nodeMatrix, scratchInv, scratchPts, 0f, 0f, column.colW, maxOf(effH, viewHeightDp), l, t, r, b, 0f,
        )
    ) {
        return false
    }
    val opacityThreshold = if (strictOpaqueUnrounded) 1.0f else OPAQUE_OPACITY_THRESHOLD
    val containmentTol = if (strictOpaqueUnrounded) 1e-3f else 1f
    if (hasArea && solid && effAlpha >= opacityThreshold &&
        rectInsideLocalBox(nodeMatrix, scratchInv, scratchPts, 0f, 0f, n.shownWidth, effH, l, t, r, b, containmentTol)
    ) {
        var insideRounded = true
        if (EXACT_NATIVE_VIEWS_ENABLED && !strictOpaqueUnrounded) {
            val radii = n.fittedRadii(n.shownWidth, effH)
            if (radii != null) {
                for (idx in 0 until 8 step 2) {
                    val lx = scratchPts[idx].coerceIn(0f, n.shownWidth)
                    val ly = scratchPts[idx + 1].coerceIn(0f, effH)
                    if (pointOutsideClosedRoundedCorners(lx, ly, n.shownWidth, effH, radii)) {
                        insideRounded = false
                        break
                    }
                }
            }
        }
        if (insideRounded) return true
    }
    if (!canDescend) return false
    if (n.isScrollable && (!hasArea || !rectInsideLocalBox(nodeMatrix, scratchInv, scratchPts, 0f, 0f, n.shownWidth, effH, l, t, r, b, 0f))) {
        return false
    }
    if (!n.isScrollable && n.clipEnabled && ((EXACT_NATIVE_VIEWS_ENABLED && (n.shownClipW <= 0f || n.shownClipH <= 0f)) || !rectInsideLocalBox(
            nodeMatrix, scratchInv, scratchPts, n.clipX, n.clipY, n.clipX + n.shownClipW, n.clipY + n.shownClipH, l, t, r, b, 0f,
        ))
    ) {
        return false
    }
    if (n.isScrollable) {
        val scrollY = shownScrollY(n)
        if (n.scrollX != 0f || scrollY != 0f) nodeMatrix.preTranslate(-wholePixels(n.scrollX, density), -wholePixels(scrollY, density))
    }
    val nextNonInertDepth = if (skipInert) nonInertDepth else nonInertDepth + 1
    for (c in n.children) {
        if (subtreeCovers(
                id = c,
                matrices = matrices,
                parentMatrix = nodeMatrix,
                scratchInv = scratchInv,
                scratchPts = scratchPts,
                parentAlpha = effAlpha,
                l = l,
                t = t,
                r = r,
                b = b,
                depth = depth + 1,
                nonInertDepth = nextNonInertDepth,
                transformFor = transformFor,
                viewHeightDp = viewHeightDp,
                hasActiveModal = hasActiveModal,
                forAccessibility = forAccessibility,
                strictOpaqueUnrounded = strictOpaqueUnrounded,
                requirePointerOpaque = requirePointerOpaque,
                hiddenReorderRowId = hiddenReorderRowId,
                visitCounter = visitCounter,
                density = density,
            )
        ) {
            return true
        }
    }
    return false
}
