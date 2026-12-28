package exact.android

import android.graphics.Canvas
import android.graphics.RenderNode
import exact.android.ExactPredictiveBack.StackFrame
import exact.android.ExactPredictiveBack.StackTarget
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

internal const val PAGE_KEYFRAMES = true
private const val PAGE_MOTION_TAIL_MAGIC = 0x4F4D4750

internal object PageKeyframesNative {
    @JvmStatic external fun sample(wire: ByteArray, seconds: Double, out: DoubleArray): Boolean
}

/** The keyframes that one page plays, and how long they last. A length of 0 changes the page at once. */
internal class PagePart(val lengthMs: Float, val wire: ByteArray)

/** What each page says about itself. An absent part leaves the movement to the platform. */
open class PageParts {
    internal var enters: PagePart? = null
    internal var leaves: PagePart? = null
}

internal val SceneEntry.movesItself get() = enters != null || leaves != null
internal fun SceneState.entersAtOnce(page: SceneNode) = entryByNode[page.id]?.enters?.lengthMs == 0f
internal val SceneEntry.leavesAtOnce get() = leaves?.lengthMs == 0f

/** Read how the pages enter and leave, after the pages themselves. */
internal fun SceneState.readPageMotion(buf: ByteBuffer) {
    val start = buf.position()
    if (buf.remaining() < 8 || buf.int != PAGE_MOTION_TAIL_MAGIC) {
        buf.position(start)
        return
    }
    val count = buf.int
    check(count in 0..buf.remaining() / 20) { "invalid page motion count $count (remaining=${buf.remaining()})" }
    fun part(): PagePart? {
        val length = buf.float
        val size = buf.int
        check(size in 0..buf.remaining()) { "invalid page motion size $size (remaining=${buf.remaining()})" }
        val wire = ByteArray(size).also(buf::get)
        return if (length < 0f) null else PagePart(length, wire)
    }
    repeat(count) {
        val page = entryByNode[buf.int]
        val enters = part()
        val leaves = part()
        page?.enters = enters
        page?.leaves = leaves
    }
}

/** Whether both pages fill the window. The system moves a sheet, and a page in a column stays. */
internal fun SceneState.playsBoth(page: SceneEntry, beneath: SceneEntry) =
    page.movesItself && fillsWindow(page) && fillsWindow(beneath)

private fun SceneState.fillsWindow(page: SceneEntry) =
    !page.isPlaceholder && page.colW == 0f && page.presentation != PRESENTATION_SHEET &&
        (page.modalGroup == 0 || entries.none { it.modalGroup == page.modalGroup && it.presentation == PRESENTATION_SHEET })

/** The scale of the height and the turn of the upper page, which only keyframes set. */
internal open class PageTurn {
    var scaleY = Float.NaN
    var degrees = 0f
}

/** The part that a page plays now. It plays by the clock, or by the finger while a Back gesture holds it. */
internal open class PageKeyframes {
    private var plays: PagePart? = null
    private var kept: PagePart? = null
    private var width = 0f
    private var height = 0f
    private var enters = false

    /** The page comes in evenly over the length of its keyframes, which do not fade it. */
    private var evenly = false
    private val look = DoubleArray(8)
    var holdsPage = false
        private set

    val playLength get() = plays?.lengthMs?.toLong()

    /** Keep what `page`, which leaves with this change, plays. */
    fun keepLeaving(page: SceneEntry, node: SceneNode): Boolean {
        kept = page.leaves
        measure(node)
        return kept != null
    }

    fun playLeave() = play(kept, entering = false)

    /** Let `page` come in. If it stays in place `over` the old one and its keyframes only move it, it fades in. */
    fun playEnter(scene: SceneState, page: SceneNode, over: Boolean) {
        measure(page)
        val part = scene.entryByNode[page.id]?.enters
        play(part, entering = true)
        evenly = over && part != null && PageKeyframesNative.sample(part.wire, 0.0, look) && look[7] >= 1.0
    }

    /** Let a finger move the page of `target`, unless one of the pages has a view that could not follow. */
    fun holdPage(scene: SceneState, target: StackTarget) {
        val page = scene.entryByNode[target.outgoingNodeId] ?: return
        val node = scene.nodes[page.nodeId] ?: return
        val drawn = (target.incomingNodeIds + node.id).all { id -> scene.nodes[id]?.let(scene::isDrawn) == true }
        if (target.backGuarded || page.leaves == null || !scene.fillsWindow(page) || !drawn) return
        measure(node)
        play(page.leaves, entering = false)
        holdsPage = true
    }

    fun releasePage() {
        plays = null
        holdsPage = false
    }

    private fun play(part: PagePart?, entering: Boolean) {
        plays = part
        enters = entering
        evenly = false
    }

    private fun measure(node: SceneNode) {
        width = node.shownWidth
        height = node.shownHeight
    }

    /** The pages after this part of the length. The one beneath stands still. */
    fun pageFrame(part: Float, over: Boolean, density: Float): StackFrame? {
        val plays = plays ?: return null
        val seconds = part.toDouble() * plays.lengthMs / 1000.0
        if (!PageKeyframesNative.sample(plays.wire, seconds, look)) return null
        val opacity = if (evenly) part else look[7].toFloat().coerceIn(0f, 1f)
        // A view in the new page stays in place, so the old page fades out over it, which looks the same.
        if (over && enters) return stillFrame(1f - opacity, opacity, over = true)
        val w = width * density
        val h = height * density
        return stillFrame(opacity, if (over) 1f - opacity else 1f, over).copy(
            outgoingTxPx = look[0].toFloat() * density + look[2].toFloat() / 100f * w,
            outgoingTyPx = look[1].toFloat() * density + look[3].toFloat() / 100f * h,
            outgoingScale = look[4].toFloat(),
            pivotXPx = w / 2f,
            pivotYPx = h / 2f,
        ).also {
            it.scaleY = look[5].toFloat()
            it.degrees = look[6].toFloat()
        }
    }

    private fun stillFrame(upper: Float, lower: Float, over: Boolean) = StackFrame(
        outgoingTxPx = 0f,
        outgoingTyPx = 0f,
        outgoingScale = 1f,
        pivotXPx = 0f,
        pivotYPx = 0f,
        cornerRadiusPx = 0f,
        scrimAlpha = 0f,
        borderAlpha = 0f,
        incomingTxPx = 0f,
        incomingScale = 1f,
        outgoingAlpha = upper,
        incomingAlpha = lower,
        slides = over,
        over = over,
    )
}

/** Whether this frame comes from the keyframes of a page that moves. */
internal val StackFrame.plays get() = !scaleY.isNaN()

/**
 * How much the upper page shows of the view `id` of the page beneath, which has the same place and is
 * drawn below that view. The view cannot be cut along an edge that turns, so it shows whole once the
 * box around the upper page has left it.
 */
internal fun StackFrame.uncovers(
    scene: SceneState,
    id: Int,
    page: Int,
    density: Float,
    transformFor: (Int) -> GestureController.TransformState?,
): Float {
    val view = scene.nodes[id]
    if (!plays || view == null) return incomingAlpha
    val place = FieldPlacement(turns = true)
    if (!place.resolve(scene, view, 0, density, transformFor)) return incomingAlpha
    val box = place.around(0f, 0f, view.shownWidth, view.shownHeight)
    val origin = ExactPredictiveBack.absOriginPx(scene, page, density)
    val x = ExactPredictiveBack.unpackOriginX(origin)
    val y = ExactPredictiveBack.unpackOriginY(origin)
    val turn = Math.toRadians(degrees.toDouble())
    val cos = abs(cos(turn)).toFloat()
    val sin = abs(sin(turn)).toFloat()
    val halfW = pivotXPx * abs(outgoingScale)
    val halfH = pivotYPx * abs(scaleY)
    val reachX = cos * halfW + sin * halfH
    val reachY = sin * halfW + cos * halfH
    val midX = pivotXPx + outgoingTxPx
    val midY = pivotYPx + outgoingTyPx
    val covers = box.left * density - x < midX + reachX && box.right * density - x > midX - reachX &&
        box.top * density - y < midY + reachY && box.bottom * density - y > midY - reachY
    return if (covers) incomingAlpha else 1f
}

/** Turn and scale the canvas about the pivot. */
internal fun Canvas.turnPage(frame: StackFrame) {
    if (frame.degrees != 0f) rotate(frame.degrees, frame.pivotXPx, frame.pivotYPx)
    val scaleY = if (frame.scaleY.isNaN()) frame.outgoingScale else frame.scaleY
    scale(frame.outgoingScale, scaleY, frame.pivotXPx, frame.pivotYPx)
}

/** Move the picture of a page. A render node turns and scales about its centre. */
internal fun RenderNode.placePage(frame: StackFrame) {
    translationY = frame.outgoingTyPx
    scaleX = frame.outgoingScale
    scaleY = if (frame.scaleY.isNaN()) frame.outgoingScale else frame.scaleY
    rotationZ = frame.degrees
}
