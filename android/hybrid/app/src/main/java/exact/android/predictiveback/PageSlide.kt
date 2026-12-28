package exact.android

import exact.android.ExactPredictiveBack.StackFrame
import exact.android.ExactPredictiveBack.StackTarget

internal const val PAGE_SLIDE_MS = 300L
private const val SLIDE_DP = 30f
private const val FADE_OUT = 0.35f

/**
 * A page that opens or closes without a finger on it. Both pages move the same short way. The old one
 * fades out before the new one fades in, as in Material's forward and backward transition:
 * https://m3.material.io/styles/motion/transitions/transition-patterns
 */
internal class PageSlide : PageKeyframes() {
    /** How far the new page has to go to its place, in dp. It is 0 while no page slides. */
    private var way = 0f
    private var closing = false

    /** Only the old page moves, over the new one. A view of its own on either page could not fade with the canvas. */
    var over = false
        private set

    /** The page beneath the one that opens, or 0. */
    var covered = 0
        private set

    /** The visits of the page that a change is about to remove and of the one beneath it. */
    private var leaving: LongArray? = null

    /** Whether one of the two holds a view of its own. */
    var leavesOver = false
        private set

    /** The page beneath the one that leaves. */
    var leavesTo = 0
        private set
    val running get() = way != 0f
    val duration get() = (if (PAGE_KEYFRAMES) playLength else null) ?: if (over) (PAGE_SLIDE_MS * FADE_OUT).toLong() else PAGE_SLIDE_MS

    /** The top page, if the change that removes these nodes lets it slide away. */
    fun leave(scene: SceneState, removed: IntArray, density: Float): SceneNode? {
        leaving = null
        val top = scene.entries.singleOrNull { it.isBackTop } ?: return null
        if (top.nodeId !in removed) return null
        val beneath = scene.beneath(top) ?: return null
        if (!scene.samePlace(top.nodeId, beneath.nodeId, density)) return null
        val node = scene.nodes[top.nodeId]?.takeIf { !it.isCovered && it.canSlide(density) } ?: return null
        if (PAGE_KEYFRAMES && top.leavesAtOnce) return null
        leavesOver = !scene.isDrawn(node) || scene.nodes[beneath.nodeId]?.let(scene::isDrawn) == false
        if (PAGE_KEYFRAMES && keepLeaving(top, node)) leavesOver = true
        leaving = longArrayOf(top.visit, beneath.visit)
        leavesTo = beneath.nodeId
        return node
    }

    fun takeLeaving() = leaving.also { leaving = null }

    /** The page that has come into view because the page above it left. */
    fun close(scene: SceneState, left: LongArray, density: Float): StackTarget? {
        val (gone, visit) = left
        if (scene.entries.any { it.visit == gone }) return null
        val page = scene.entries.singleOrNull { it.visit == visit && it.selected } ?: return null
        val node = scene.nodes[page.nodeId]?.takeIf { !it.isCovered && it.canSlide(density) } ?: return null
        // The picture has a surface only if it was taken to go over this page.
        if (!leavesOver && !scene.isDrawn(node)) return null
        begin(node, closing = true, over = leavesOver)
        if (PAGE_KEYFRAMES) playLeave()
        return alone(node)
    }

    /** `page` over the one that was in view before, if the change has just opened it there. */
    fun open(scene: SceneState, page: StackTarget?, before: LongArray, density: Float): StackTarget? {
        if (page == null || page.outgoingVisit in before) return null
        val node = scene.nodes[page.outgoingNodeId] ?: return null
        val beneath = scene.beneath(scene.entryByNode[node.id] ?: return null) ?: return null
        val old = scene.nodes[beneath.nodeId] ?: return null
        // A replacement and a switch of tabs have another page beneath them.
        if (beneath.visit !in before || !old.isCovered || !ExactPredictiveBack.isPaintedBefore(scene, old.id, node.id)) return null
        if (!node.canSlide(density) || !old.canSlide(density)) return null
        if (PAGE_KEYFRAMES && scene.entersAtOnce(node)) return null
        val over = !scene.isDrawn(node) || !scene.isDrawn(old)
        if (over && !scene.samePlace(node.id, old.id, density)) return null
        begin(node, closing = false, over)
        if (PAGE_KEYFRAMES) playEnter(scene, node, over)
        covered = old.id
        return if (over) alone(node) else page.over(intArrayOf(old.id))
    }

    /** A page that is in view, without one over it in the scene. */
    private fun alone(page: SceneNode) =
        StackTarget(ExactPredictiveBack.UNSET_VISIT, 0, intArrayOf(page.id), backGuarded = false)

    private fun begin(page: SceneNode, closing: Boolean, over: Boolean) {
        this.closing = closing
        this.over = over
        way = if (closing != (page.flags and FLAG_LAYOUT_RTL != 0)) -SLIDE_DP else SLIDE_DP
    }

    /** The pages after this part of the `duration`. */
    fun frame(part: Float, density: Float): StackFrame {
        if (PAGE_KEYFRAMES) pageFrame(part, over, density)?.let { return it }
        val elapsed = if (over) part * FADE_OUT else part
        val moved = ExactPredictiveBack.easeProgress(elapsed)
        val old = -way * density * moved
        val new = if (over) 0f else way * density * (1f - moved)
        val oldAlpha = (1f - elapsed / FADE_OUT).coerceAtLeast(0f)
        val newAlpha = if (over) 1f - oldAlpha else ((elapsed - FADE_OUT) / (1f - FADE_OUT)).coerceAtLeast(0f)
        val oldIsUpper = closing || over
        return StackFrame(
            outgoingTxPx = if (oldIsUpper) old else new,
            outgoingTyPx = 0f,
            outgoingScale = 1f,
            pivotXPx = 0f,
            pivotYPx = 0f,
            cornerRadiusPx = 0f,
            scrimAlpha = 0f,
            borderAlpha = 0f,
            incomingTxPx = if (oldIsUpper) new else old,
            incomingScale = 1f,
            outgoingAlpha = if (oldIsUpper) oldAlpha else newAlpha,
            incomingAlpha = if (oldIsUpper) newAlpha else oldAlpha,
            slides = true,
            over = over,
        )
    }

    fun end() {
        if (PAGE_KEYFRAMES) releasePage()
        way = 0f
        over = false
        covered = 0
    }
}

/** The page right under `page` in the same outlet, unless one of them is a sheet, a modal or a column. */
private fun SceneState.beneath(page: SceneEntry): SceneEntry? =
    entries.filter { it.selected && it.outlet == page.outlet && it.order < page.order }.maxByOrNull { it.order }
        ?.takeIf { if (PAGE_KEYFRAMES) it.isPlain && page.isPlain || playsBoth(page, it) else it.isPlain && page.isPlain }

private val SceneEntry.isPlain
    get() = !isPlaceholder && presentation == 0 && modalGroup == 0 && colW == 0f

/** The picture of one page is drawn where the other is. */
private fun SceneState.samePlace(a: Int, b: Int, density: Float) =
    ExactPredictiveBack.absOriginPx(this, a, density) == ExactPredictiveBack.absOriginPx(this, b, density)

private fun SceneNode.canSlide(density: Float): Boolean =
    shownWidth > 0f && shownHeight > 0f && maxOf(shownWidth, shownHeight) * density <= MAX_EXIT_RENDER_NODE_PX

/** Whether the canvas draws all of the page, with no field, video or other view of its own in it. */
internal fun SceneState.isDrawn(node: SceneNode): Boolean = when (node.kind) {
    KIND_FIELD, KIND_VIDEO, KIND_FRAME, KIND_NATIVE_VIEW -> false
    else -> !(NATIVE_CONTROLS && node.nativeControl) &&
        node.children.all { id -> nodeById(id)?.let { it.isDialogRoot || isDrawn(it) } != false }
}
