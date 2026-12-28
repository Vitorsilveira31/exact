package exact.android

import android.widget.OverScroller
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.roundToInt
import kotlin.math.sign

internal const val SCROLL_SNAP = true
// UIKit's own paging ignores 200 and follows 300.
private const val FLICK_SPEED = 250f

open class ScrollSnapHost : ScrollZoomHost() {
    internal class Port(
        val axes: Int, val mandatory: Boolean, val top: Float, val right: Float, val bottom: Float, val left: Float, val runs: List<Run>? = null,
    )

    internal class Area(
        val xAlign: Int, val yAlign: Int, val stop: Boolean, val x: Float, val y: Float, val width: Float, val height: Float,
    )

    internal class Run(val first: Int, val count: Int, val step: Float, val area: Area) {
        fun row(index: Int) = Area(
            0, area.yAlign, area.stop, 0f, area.y + (index - first) * step, 0f, area.height,
        )

        // The neighbours of the projection and origin include the nearest and first intervening stops.
        fun candidates(edge: Float, length: Float, near: Float, visit: (Int, Area) -> Unit) {
            val excess = area.height - length
            fun around(shift: Float) {
                val at = ((near + edge - area.y - shift) / step).toInt().coerceIn(0, count - 1)
                for (i in maxOf(0, at - 1)..minOf(count - 1, at + 2)) {
                    visit(-1 - first - i, row(first + i))
                }
            }
            if (excess > 0f) {
                around(0f)
                around(excess)
            } else {
                around(when (area.yAlign) {
                    1 -> 0f
                    2 -> excess
                    else -> excess / 2
                })
            }
        }
    }

    private fun readRuns(buf: ByteBuffer): List<Run> {
        check(buf.remaining() >= 4)
        val size = buf.int
        check(size in 0..buf.remaining())
        val fields = ByteArray(size).also { buf.get(it) }.decodeToString().split(' ')
        check(fields.size >= 6 && fields.size % 2 == 0)
        fun number(i: Int) = checkNotNull(fields[i].toDoubleOrNull()?.takeIf { it.toFloat().isFinite() })
        val align = checkNotNull(fields[0].toIntOrNull())
        check(align in 1..3 && (fields[1] == "0" || fields[1] == "1"))
        val stop = fields[1] == "1"
        var y = number(2)
        val extra = number(3)
        val runs = ArrayList<Run>()
        var first = 0
        for (i in 4 until fields.size step 2) {
            val count = checkNotNull(fields[i].toIntOrNull())
            val step = number(i + 1)
            check(count in 1..Int.MAX_VALUE - first && step >= 0)
            if (step > 0) {
                val height = maxOf(0f, (step + extra).toFloat())
                check(height.isFinite() && step.toFloat() > 0)
                val area = Area(0, align, stop, 0f, y.toFloat(), 0f, height)
                runs.add(Run(first, count, step.toFloat(), area))
            }
            first += count
            y += count * step
            check(y.toFloat().isFinite())
        }
        return runs
    }

    /** The areas at which a scroller rests, or 0 on an axis where it rests at none. */
    private class Rest(val generation: Int, var x: Int, var y: Int)

    internal val snapPorts = HashMap<Int, Port>()
    private val rests = HashMap<Int, Rest>()
    // Scrollers that moved with their stop, until the canvas that shows them reports the offset.
    private val kept = LinkedHashMap<Int, ScrollOwner>()
    // A node can change its nearest scroller without changing its id.
    private val owners = HashMap<Int, Int>()
    internal val snapAreas = HashMap<Int, MutableMap<Int, Area>>()
    /** Scrollers that `SnapSettles` still has to bring to a stop. */
    internal val unrested = HashSet<Int>()
    private var dragOwner: Any? = null
    private var dragAcross = false
    private var settling = false
    private var dragFrom = Float.NaN
    private var dragStart = Float.NaN
    // The shift of the content when the drag began. The drag's offsets move with it.
    private var dragShift = 0f
    private var pixel = 0f
    // Where the fling that runs ends, before its content shifts, or NaN.
    private var glideEnd = Float.NaN

    /** How far the content has shifted along y during the fling, like `SceneNode.glideX`. */
    private var glideY = 0f

    internal fun clearSnap() {
        snapPorts.clear()
        owners.clear()
        snapAreas.clear()
    }

    internal fun removeSnap(id: Int) {
        snapPorts.remove(id)
        val owner = owners.remove(id) ?: return
        val group = snapAreas.getValue(owner)
        group.remove(id)
        if (group.isEmpty()) snapAreas.remove(owner)
    }

    internal fun readSnap(id: Int, geometry: Int, buf: ByteBuffer) {
        removeSnap(id)
        if (geometry and 32 != 0) {
            val axes = buf.get().toInt()
            val mandatory = buf.get().toInt()
            check(axes in 1..3 && mandatory in 0..3)
            val port = Port(
                axes, mandatory and 1 != 0, buf.float, buf.float, buf.float, buf.float,
                if (mandatory and 2 != 0) readRuns(buf) else null,
            )
            check(port.top.isFinite() && port.right.isFinite() && port.bottom.isFinite() && port.left.isFinite())
            snapPorts[id] = port
        }
        if (geometry and 64 != 0) {
            val owner = buf.int
            val x = buf.get().toInt()
            val y = buf.get().toInt()
            val stop = buf.get().toInt()
            check(owner != 0 && x in 0..3 && y in 0..3 && x + y > 0 && stop in 0..1)
            val area = Area(x, y, stop != 0, buf.float, buf.float, buf.float, buf.float)
            check(area.x.isFinite() && area.y.isFinite() && area.width.isFinite() && area.height.isFinite())
            check(area.width >= 0f && area.height >= 0f)
            owners[id] = owner
            snapAreas.getOrPut(owner) { HashMap() }[id] = area
        }
    }

    // A write can move away and back between touch-down and axis lock.
    internal fun cancelSnapSettle(node: SceneNode? = null, x: Boolean = true, y: Boolean = true) {
        rests[node?.id]?.let {
            if (x) it.x = 0
            if (y) it.y = 0
        }
        if (node != null && node.inputToken !== dragOwner) return
        val written = if (dragAcross) x else y
        if (written) settling = false
    }

    internal fun beginSnap(node: SceneNode, across: Boolean, scroller: OverScroller, density: Float) {
        val owner = node.inputIdentity()
        val offset = if (across) node.scrollX else node.scrollY
        dragFrom = offset
        dragStart = offset
        if (settling && owner === dragOwner && across == dragAcross) {
            val at = if (across) scroller.currX else scroller.currY
            val end = if (across) scroller.finalX else scroller.finalY
            val moved = shift(node, across)
            if (at != end && at == ((offset - moved) * density).roundToInt()) dragFrom = end / density + moved
        }
        dragShift = shift(node, across)
        settling = false
        dragOwner = owner
        dragAcross = across
        pixel = 1f / density
    }

    internal fun beginGlide(scroller: OverScroller, density: Float) {
        glideEnd = (if (dragAcross) scroller.finalX else scroller.finalY) / density
        glideY = 0f
    }

    // A placed list draws the gesture offset minus its translated start.
    internal fun glideShift(node: SceneNode, start: Float) =
        if (start != 0f && snapPorts[node.id]?.runs != null) glideY + start else glideY

    internal fun endGlide() {
        glideEnd = Float.NaN
    }

    private fun shift(node: SceneNode, across: Boolean) = if (across) node.glideX else glideY

    private fun drags(node: SceneNode, across: Boolean) =
        dragOwner != null && node.inputToken === dragOwner && across == dragAcross

    /** The offset of a scroller, or where its fling ends. */
    private fun offset(node: SceneNode, across: Boolean) = when {
        !glideEnd.isNaN() && drags(node, across) -> glideEnd + shift(node, across)
        across -> node.scrollX
        else -> node.scrollY
    }

    internal fun Port.leading(across: Boolean) = if (across) left else top
    internal fun Port.length(node: SceneNode, across: Boolean) =
        if (across) node.shownWidth - left - right else node.shownHeight - top - bottom

    /** The offset where an area rests, before the range limits it, or NaN. */
    internal fun Port.stop(area: Area, across: Boolean, length: Float, near: Float): Float {
        val start = (if (across) area.x else area.y) - leading(across)
        val excess = (if (across) area.width else area.height) - length
        val align = if (across) area.xAlign else area.yAlign
        return when {
            align == 0 -> Float.NaN
            // An oversized card can fill the visible interval at more than one offset.
            excess > 0f -> near.coerceIn(start, start + excess)
            align == 1 -> start
            align == 2 -> start + excess
            else -> start + excess / 2
        }
    }

    // At the end of the range several areas can share one offset. The one whose own stop is
    // nearest counts.
    private fun Port.resting(node: SceneNode, across: Boolean): Int {
        val length = length(node, across)
        val group = snapAreas[node.id]
        if (group == null || axes and (if (across) 1 else 2) == 0 || length <= 0f) return 0
        val at = offset(node, across)
        val maximum = if (across) node.maxScrollX else node.maxScrollY
        var best = 0
        var distance = Float.POSITIVE_INFINITY
        fun consider(id: Int, area: Area) {
            val stop = stop(area, across, length, at)
            if (stop.isNaN() || abs(stop.coerceIn(0f, maximum) - at) > 0.5f) return
            val delta = abs(stop - at)
            if (delta < distance || (delta == distance && id < best)) {
                best = id
                distance = delta
            }
        }
        if (!across && runs != null) {
            for (run in runs) run.candidates(top, length, at, ::consider)
        } else {
            for ((id, area) in group) consider(id, area)
        }
        return best
    }

    /** Before a revision, notes the stop at which each scroller rests. */
    internal fun holdStops(nodes: Map<Int, SceneNode>, renewed: IntArray) {
        rests.clear()
        for ((id, port) in snapPorts) {
            val node = nodes[id] ?: continue
            if (id in renewed) continue
            val x = port.resting(node, true)
            val y = port.resting(node, false)
            if (x != 0 || y != 0) rests[id] = Rest(node.generation, x, y)
        }
    }

    /**
     * After the revision, a scroller stays at that stop (CSS Scroll Snap 1, section 6.3). A finger
     * or a fling on it goes on from there.
     */
    internal fun keepStops(nodes: Map<Int, SceneNode>, placed: (SceneNode) -> Boolean, moved: (SceneNode) -> Unit) {
        for ((id, rest) in rests) {
            val node = nodes[id]?.takeIf { it.generation == rest.generation } ?: continue
            val port = snapPorts[id] ?: continue
            fun place(across: Boolean, area: Int): Float {
                val at = if (across) node.scrollX else node.scrollY
                val length = port.length(node, across)
                if (area == 0 || length <= 0f || port.axes and (if (across) 1 else 2) == 0) return at
                val from = offset(node, across)
                val maximum = if (across) node.maxScrollX else node.maxScrollY
                val target = if (area < 0) {
                    val index = -1 - area
                    port.runs?.firstOrNull { index - it.first in 0 until it.count }?.row(index)
                } else snapAreas[id]?.get(area)
                val stop = target?.let { port.stop(it, across, length, from) } ?: Float.NaN
                val shift = when {
                    !stop.isNaN() -> stop.coerceIn(0f, maximum) - from
                    port.mandatory -> nearestStop(node, across, from) - from
                    else -> 0f
                }
                // Display pixels round the offset.
                if (abs(shift) <= 0.5f) return at
                if (drags(node, across)) {
                    if (across) node.glideX += shift else glideY += shift
                }
                return (at + shift).coerceIn(0f, maximum)
            }
            val x = place(true, rest.x)
            // Placement keeps the visible rows still. A distant stop can move independently.
            val y = if (placed(node)) {
                if (rest.y < 0 && drags(node, false) && !glideEnd.isNaN()) place(false, rest.y)
                node.scrollY
            } else place(false, rest.y)
            if (x == node.scrollX && y == node.scrollY) continue
            if (node.moveScroll(x, y)) kept[id] = ScrollOwner(node, settled = true)
            moved(node)
        }
        rests.clear()
    }

    /** Hands out the scrollers that moved with their stop and that a canvas shows. */
    internal fun takeKeptStops(nodes: Map<Int, SceneNode>, shown: (SceneNode) -> Boolean): Map<Int, ScrollOwner>? {
        if (kept.isEmpty()) return null
        kept.entries.removeAll { (id, owner) -> nodes[id]?.let(owner::matches) != true }
        val due = kept.filterKeys { shown(nodes.getValue(it)) }
        kept.keys.removeAll(due.keys)
        return due
    }

    internal fun nearestStop(node: SceneNode, across: Boolean, at: Float): Float {
        val held = settling
        return snapTarget(node, across, at, free = true).also { settling = held }
    }

    /** `speed` is the speed of the offset at the release, in points a second. */
    internal fun snapTarget(node: SceneNode, across: Boolean, projected: Float, speed: Float = 0f, free: Boolean = false): Float {
        val port = snapPorts[node.id] ?: return projected
        val group = snapAreas[node.id] ?: return projected
        val axis = if (across) 1 else 2
        if (port.axes and axis == 0) return projected
        val length = port.length(node, across)
        if (length <= 0f) return projected
        val maximum = if (across) node.maxScrollX else node.maxScrollY
        val sameDrag = !free && dragOwner != null && dragOwner === node.inputToken && across == dragAcross
        val way = if (port.mandatory && sameDrag && abs(speed) > FLICK_SPEED) speed.sign else 0f
        val offset = if (across) node.scrollX else node.scrollY
        // A finger that turned back flicks from the place where it lifts.
        val moved = shift(node, across) - dragShift
        val from = if (way * (offset - dragStart - moved) < 0f) offset else dragFrom + moved
        // The nearest stop on the side of a flick.
        var ahead = Float.NaN
        var first = projected
        var nearest = projected
        var nearestAlways = false
        var distance = Float.POSITIVE_INFINITY
        fun consider(area: Area) {
            val target = port.stop(area, across, length, projected).coerceIn(0f, maximum)
            if (target.isNaN()) return
            val start = (if (across) area.x else area.y) - port.leading(across)
            val excess = (if (across) area.width else area.height) - length
            if (area.stop && sameDrag) {
                // Enter an oversized card at its near edge. Allow one pixel for rounding at the starting stop.
                val stop = if (excess <= 0f) target else {
                    (if (projected > from) start else start + excess).coerceIn(0f, maximum)
                }
                // A flick only stops on its own side.
                if (projected > from) {
                    if (way >= 0f && stop > from + pixel && stop < first) first = stop
                } else if (way <= 0f && stop < from - pixel && stop > first) {
                    first = stop
                }
            }
            val delta = abs(target - projected)
            if (way * (target - from) > pixel) {
                val best = abs(ahead - projected)
                if (ahead.isNaN() || delta < best || (delta == best && way * target < way * ahead)) ahead = target
            }
            if (delta < distance || (delta == distance && target < nearest)) {
                nearest = target
                nearestAlways = area.stop
                distance = delta
            } else if (target == nearest && area.stop) {
                nearestAlways = true
            }
        }
        if (!across && port.runs != null) {
            for (run in port.runs) {
                run.candidates(port.top, length, projected) { _, area -> consider(area) }
                if (sameDrag) run.candidates(port.top, length, from) { _, area -> consider(area) }
            }
        } else {
            for (area in group.values) consider(area)
        }
        // Count an always stop once, even when the native fling lands on it exactly.
        val snap = port.mandatory || distance <= length / 3
        // So does every stop that a flick turns to.
        settling = first != projected || snap && nearestAlways || !ahead.isNaN()
        if (first != projected) return first
        // A flick turns to the next stop even if its destination falls short of halfway.
        if (!ahead.isNaN()) return ahead
        return if (snap) nearest else projected
    }
}

internal fun snapSettles(view: ExactCanvasView, scene: SceneState) = SnapSettles(view, scene)

/**
 * Brings a scroller to its stop when its own scroll was cut short. The canvas can scroll another one
 * meanwhile.
 */
internal class SnapSettles(private val view: ExactCanvasView, private val scene: SceneState) {
    /** [gesture] owns the movement of a placed list, if one has begun. */
    private class Settle(val owner: ScrollOwner, val across: Boolean, var gesture: Any?) {
        var scroller: OverScroller? = null
        // How far the content had shifted along y before the canvas let go of the scroller.
        var shift = 0f
    }

    private val settles = LinkedHashMap<Int, Settle>()
    private val frame = Runnable(::step)

    /** Null where the scroller can rest anywhere along the axis that moved. A reveal, without a [gesture], moves both. */
    private fun settle(node: SceneNode?, across: Boolean, gesture: Any?): Settle? {
        val port = scene.snapPorts[node?.id]?.takeIf { it.mandatory } ?: return null
        val axes = port.axes
        if (gesture != null && axes and (if (across) 1 else 2) == 0) return null
        return Settle(ScrollOwner(node!!), across && axes != 2 || axes == 1, gesture).also {
            settles[node.id] = it
            scene.unrested.add(node.id)
        }
    }

    /** Takes over a fling as it runs. Returns whether the scroller has to reach a stop. */
    fun carry(node: SceneNode?, across: Boolean, fling: OverScroller, gesture: Any?): Boolean {
        if (node == null) return false
        val settle = settle(node, across, gesture) ?: return false
        settle.scroller = fling
        settle.shift = scene.glideShift(node, scene.scrollStart(node, false))
        stepNext()
        return true
    }

    /** Notes a scroller that stopped, until [letSettle]. */
    fun hold(node: SceneNode?, across: Boolean, gesture: Any?) {
        settle(node, across, gesture)
    }

    /** A finger stops the scrollers that it touches. */
    fun hold(hits: CanvasHitResult) {
        for ((id, settle) in settles) if (id in hits.scrollables) settle.scroller = null
    }

    /** Whether a finger keeps this scroller from going on to its stop. */
    fun isHeld(id: Int) = settles[id]?.scroller == null

    /** Another scroll moves this one, and reports its end. */
    fun take(node: SceneNode) {
        val settle = settles.remove(node.id) ?: return
        scene.unrested.remove(node.id)
        if (LIST_PLACEMENT) scene.placements.rest(scene, node.id, settle.gesture)
    }

    /** An offset that the app writes takes its scroller. */
    fun takeWritten() {
        for (settle in settles.values.toList()) {
            if (scene.wroteScroll(settle.owner.id, settle.across)) scene.nodes[settle.owner.id]?.let(::take)
        }
    }

    /** Sends each scroller that is held off its stop there. */
    fun letSettle() {
        for (settle in settles.values.toList()) {
            if (settle.scroller != null) continue
            val node = mounted(settle) ?: continue
            settle.scroller = OverScroller(view.context)
            if (!aim(settle, node)) {
                take(node)
                continue
            }
            if (LIST_PLACEMENT && !settle.across && settle.gesture == null) {
                settle.gesture = settle
                scene.placements.begin(scene, node.id, settle)
            }
            stepNext()
        }
    }

    /** The view goes away, so nothing shows the rest of the motion. */
    fun land() {
        for (settle in settles.values.toList()) mounted(settle)?.let { land(settle, it) }
        view.removeCallbacks(frame)
    }

    private fun mounted(settle: Settle): SceneNode? {
        val id = settle.owner.id
        scene.nodes[id]?.takeIf(settle.owner::matches)?.let { return it }
        settles.remove(id)
        scene.unrested.remove(id)
        return null
    }

    /** Whether the nearest stop is elsewhere. The content can have changed on the way. */
    private fun aim(settle: Settle, node: SceneNode): Boolean {
        val density = view.primitives.density
        val at = if (settle.across) node.scrollX else node.scrollY
        val from = (at * density).roundToInt()
        val delta = (scene.nearestStop(node, settle.across, at) * density).roundToInt() - from
        if (delta == 0) return false
        settle.shift = 0f
        if (settle.across) node.glideX = 0f
        settle.scroller?.startScroll(from, from, if (settle.across) delta else 0, if (settle.across) 0 else delta)
        return true
    }

    /** One step a frame moves every scroller. */
    private fun stepNext() {
        view.removeCallbacks(frame)
        view.postOnAnimation(frame)
    }

    private fun step() {
        for (settle in settles.values.toList()) {
            val scroller = settle.scroller ?: continue
            val node = mounted(settle) ?: continue
            if (!scene.canReplayScroll(node, view.renderRootOverride)) {
                land(settle, node)
                continue
            }
            scroller.computeScrollOffset()
            view.moveAlong(node, settle.across, place(settle, node, scroller.currX, scroller.currY))
            if (scroller.isFinished && !aim(settle, node)) finish(settle, node)
        }
        if (settles.values.any { it.scroller != null }) stepNext()
        view.invalidate()
    }

    private fun place(settle: Settle, node: SceneNode, x: Int, y: Int): Float {
        val at = if (settle.across) x / view.primitives.density + node.glideX else y / view.primitives.density + settle.shift
        return at.coerceIn(scene.scrollStart(node, settle.across), scene.scrollLimit(node, settle.across))
    }

    private fun land(settle: Settle, node: SceneNode) {
        if (node.shownWidth > 0f && node.shownHeight > 0f) {
            val across = settle.across
            val end = settle.scroller?.let { place(settle, node, it.finalX, it.finalY) }
            val stop = scene.nearestStop(node, across, end ?: if (across) node.scrollX else node.scrollY)
            if (across) node.moveScroll(stop, node.scrollY) else node.moveScroll(node.scrollX, stop)
        }
        finish(settle, node, shown = false)
    }

    private fun finish(settle: Settle, node: SceneNode, shown: Boolean = true) {
        settles.remove(node.id)
        scene.unrested.remove(node.id)
        if (shown) view.reports.offer(node, force = true)
        view.reports.end(node.id)
        if (LIST_PLACEMENT) scene.placements.rest(scene, node.id, settle.gesture)
        view.onMotion?.invoke()
    }
}
