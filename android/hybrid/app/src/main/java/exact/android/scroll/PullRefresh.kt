package exact.android

import android.animation.ValueAnimator
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.os.Build
import android.os.SystemClock
import android.view.WindowInsets
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction
import android.view.animation.PathInterpolator
import kotlin.math.floor

internal const val PULL_REFRESH = true

/** On a scroller: a pull at its top sends `refresh`. */
internal const val FLAG_REFRESH = FLAG_FIELD_INPUT
/** On a scroller: its indicator stays. */
internal const val FLAG_REFRESHING = FLAG_FIELD_CHANGE

private const val REFRESH = 28
private const val AX_REFRESH = 0x02050000

// Sizes in dp, times in ms and the motion are those of SwipeRefreshLayout and CircularProgressDrawable
// (developer.android.com/reference/androidx/swiperefreshlayout/widget/SwipeRefreshLayout).
private const val DISC = 40f
private const val TRIGGER = 64f
private const val DRAG_RATE = 0.5f
private const val SETTLE = 200f
private const val GROW = 400f
private const val SHRINK = 150f
private const val FADE = 300f
private const val CYCLE = 1332f
private const val FAINT = 0.3f
private const val MAX_ARC = 0.8f
private const val MIN_ARC = 0.01f
private const val RADIUS = 8.75f
private const val STROKE = 2.5f
private const val ARROW_WIDTH = 10f
private const val ARROW_HEIGHT = 5f

private enum class Phase { PULLED, RESTING, RETURNING, SHRINKING }

/** The indicator of one scroller. Positions are the top of its disc, in dp below the top of the scroller. */
internal class RefreshIndicator(val generation: Int) {
    private var phase = Phase.RETURNING
    private var since = 0L
    private var from = -DISC
    private var grows = false
    private var brightSince = 0L

    /** How far the finger has pulled, after its resistance. */
    var over = 0f
        private set

    /** The part of the system bars that lies over the scroller. */
    var inset = 0f

    /** The app has not answered to a `refresh` yet. */
    var waiting = false

    val pulled get() = phase == Phase.PULLED
    val rests get() = phase == Phase.RESTING
    val triggers get() = over > TRIGGER

    /** Whether the next frame differs from the one at [now]. A finger that rests holds the indicator still. */
    fun moves(now: Long) = !pulled || triggers && now - brightSince < FADE

    /** Takes a move of the finger and returns what is left of it for the rows. */
    fun pull(by: Float, now: Long): Float {
        val moved = over + by * DRAG_RATE
        val faint = !triggers
        over = moved.coerceAtLeast(0f)
        if (faint && triggers) brightSince = now
        return minOf(moved, 0f) / DRAG_RATE
    }

    fun begin() {
        phase = Phase.PULLED
        over = 0f
    }

    fun rest(now: Long, hidden: Boolean) {
        grows = hidden
        move(Phase.RESTING, now)
    }

    fun goBack(now: Long) = move(Phase.RETURNING, now)

    fun shrink(now: Long) = move(Phase.SHRINKING, now)

    private fun move(next: Phase, now: Long) {
        from = top(now)
        phase = next
        since = now
    }

    private fun way(now: Long, time: Float) = ((now - since) / time).coerceIn(0f, 1f)

    private fun top(now: Long): Float = when (phase) {
        Phase.PULLED -> pulledTop()
        Phase.RESTING -> if (grows) restingTop() else from + (restingTop() - from) * slowing(way(now, SETTLE))
        Phase.RETURNING -> from + (-DISC - from) * slowing(way(now, SETTLE))
        Phase.SHRINKING -> from
    }

    private fun restingTop() = TRIGGER - DISC + inset

    /** How far the pull goes beyond the trigger, from 0 to 0.5. */
    private fun tension(): Float {
        val reach = TRIGGER + inset
        val quarter = ((over - TRIGGER) / reach).coerceIn(0f, 2f) / 4f
        return (quarter - quarter * quarter) * 2f
    }

    private fun pulledTop() = -DISC + (TRIGGER + inset) * (minOf(1f, over / TRIGGER) + tension() * 2f)

    private fun slowing(way: Float) = 1f - (1f - way) * (1f - way)

    /** Draws the indicator at [now], or at the end of its way without [moving]. Returns whether it still shows. */
    fun draw(
        canvas: Canvas, brush: RefreshBrush, middle: Float, density: Float, ink: Int, ground: Int, now: Long, moving: Boolean,
    ): Boolean {
        val at = if (moving) now else Long.MAX_VALUE / 2
        val gone = when (phase) {
            Phase.PULLED, Phase.RESTING -> false
            Phase.RETURNING -> way(at, SETTLE) == 1f
            Phase.SHRINKING -> way(at, SHRINK) == 1f
        }
        if (gone) return false
        val scale = when {
            phase == Phase.SHRINKING -> 1f - way(at, SHRINK)
            phase == Phase.RESTING && grows -> way(at, GROW)
            else -> 1f
        }
        val save = canvas.save()
        canvas.translate(middle, (top(at) + DISC / 2f) * density)
        canvas.scale(density * scale, density * scale)
        brush.disc.color = ground
        canvas.drawCircle(0f, 0f, DISC / 2f, brush.disc)
        when (phase) {
            Phase.PULLED -> {
                val bright = if (triggers) ((at - brightSince) / FADE).coerceIn(0f, 1f) else 0f
                drawPull(canvas, brush, ink, 1f, FAINT + (1f - FAINT) * bright)
            }
            Phase.RESTING -> {
                val spun = at - since - (if (grows) GROW else SETTLE).toLong()
                if (!moving) brush.ring(canvas, ink, 1f, 0f, MAX_ARC, 0f)
                else if (spun >= 0) drawSpin(canvas, brush, ink, spun.toFloat())
                else if (!grows) drawPull(canvas, brush, ink, 1f - way(at, SETTLE), 1f)
            }
            Phase.RETURNING, Phase.SHRINKING -> {}
        }
        canvas.restoreToCount(save)
        return true
    }

    private fun arc() = maxOf(minOf(1f, over / TRIGGER) - 0.4f, 0f) * 5f / 3f

    private fun turn() = (-0.25f + 0.4f * arc() + tension() * 2f) * 0.5f

    private fun drawPull(canvas: Canvas, brush: RefreshBrush, ink: Int, arrow: Float, alpha: Float) {
        val end = minOf(MAX_ARC, arc() * MAX_ARC)
        brush.ring(canvas, ink, alpha, turn(), end, minOf(1f, arc()) * arrow)
    }

    private fun drawSpin(canvas: Canvas, brush: RefreshBrush, ink: Int, spun: Float) {
        var start = 0f
        var turn = 0f
        var time = spun
        if (!grows) {
            // The arc of the pull closes first, on its way to a full turn.
            val end = minOf(MAX_ARC, arc() * MAX_ARC)
            val target = floor(turn() / MAX_ARC) + 1f
            val closing = spun / (CYCLE / 2f)
            if (closing < 1f) {
                val tail = (end - MIN_ARC) * closing
                return brush.ring(canvas, ink, 1f, tail + turn() + (target - turn()) * closing, end - tail, 0f)
            }
            start = end - MIN_ARC
            turn = target
            time -= CYCLE / 2f
        }
        val cycles = floor(time / CYCLE)
        val way = time / CYCLE - cycles
        val span = MAX_ARC - MIN_ARC
        val head = span * brush.ease.getInterpolation(minOf(1f, way * 2f))
        val tail = span * brush.ease.getInterpolation(maxOf(0f, way * 2f - 1f))
        // Each cycle begins where the arc before it closed. The step of MIN_ARC halfway is the platform's.
        start += cycles * (span - MIN_ARC) + if (way < 0.5f) 0f else tail - MIN_ARC
        turn += (1f - span + 0.6f) * (cycles + way)
        brush.ring(canvas, ink, 1f, (start + turn) % 1f, head - tail + MIN_ARC, 0f)
    }
}

/** The paints that the indicators of a scene share. Units are dp. */
internal class RefreshBrush {
    val disc = Paint(Paint.ANTI_ALIAS_FLAG).apply { setShadowLayer(3.5f, 0f, 1.75f, 0x1E000000) }
    val ease = PathInterpolator(0.4f, 0f, 0.2f, 1f)
    private val line = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        strokeWidth = STROKE
        strokeCap = Paint.Cap.SQUARE
    }
    private val head = Path()

    /** An arc of [sweep] turns from [start], with an [arrow] of that scale at its end. */
    fun ring(canvas: Canvas, ink: Int, alpha: Float, start: Float, sweep: Float, arrow: Float) {
        line.color = (ink and 0xffffff) or (((ink ushr 24) * alpha).toInt() shl 24)
        line.style = Paint.Style.STROKE
        canvas.drawArc(-RADIUS, -RADIUS, RADIUS, RADIUS, start * 360f, sweep * 360f, false, line)
        if (arrow <= 0f) return
        val half = ARROW_WIDTH * arrow / 2f
        head.rewind()
        head.moveTo(RADIUS - half, STROKE / 2f)
        head.lineTo(RADIUS + half, STROKE / 2f)
        head.lineTo(RADIUS, STROKE / 2f + ARROW_HEIGHT * arrow)
        head.close()
        line.style = Paint.Style.FILL
        canvas.rotate((start + sweep) * 360f, 0f, 0f)
        canvas.drawPath(head, line)
    }
}

/** Pull to refresh of `list` and `scroll` (LLP 1172.002). */
open class PullRefreshHost : SelectHost() {
    /** By the id of the scroller: a whole delta replaces the nodes. */
    internal val indicators = HashMap<Int, RefreshIndicator>()
    /** The drag has sent its indicator back. The rest of its way down stretches no edge. */
    internal var pullEnded = false
    internal val refreshBrush by lazy(LazyThreadSafetyMode.NONE, ::RefreshBrush)
}

private val SceneNode.hearsRefresh
    get() = isScrollable && !isDisabled && flags and (FLAG_REFRESH or FLAG_REFRESHING) == FLAG_REFRESH

private fun SceneState.indicatorOf(node: SceneNode) = indicators[node.id]?.takeIf { it.generation == node.generation }

internal fun SceneState.canPull(node: SceneNode) = node.hearsRefresh && indicatorOf(node)?.waiting != true

private fun SceneState.indicate(node: SceneNode) =
    indicatorOf(node) ?: RefreshIndicator(node.generation).also { indicators[node.id] = it }

/**
 * The scroller that a drag pulls: the drag goes down, and every scroller under it, up to one that hears
 * `refresh`, is at its top.
 */
internal fun SceneState.pullTarget(hit: CanvasHitResult, dx: Float, dy: Float): SceneNode? {
    if (dy <= 0f || horizontalDrag(dx, dy)) return null
    for (index in hit.scrollables.indices) {
        val node = hit.scrollerAt(index, this, PAN_UP) ?: continue
        if (node.scrollY > scrollStart(node, false)) return null
        if (node.flags and FLAG_REFRESH != 0) return node.takeIf(::canPull)
    }
    return null
}

/** Begins a pull if the drag has one finger and a target. Returns the scroller that takes the drag. */
internal fun SceneState.beginPull(
    hit: CanvasHitResult?, lock: ExactCanvasView.ScrollAxisLock, dx: Float, dy: Float, fingers: Int,
): ExactCanvasView.ScrollAxisLock {
    pullEnded = false
    if (hit == null || fingers != 1) return lock
    val node = pullTarget(hit, dx, dy) ?: return lock
    indicate(node).begin()
    // A sideways scroller can have taken a drag that no other scroller wants.
    return if (lock.axis == ExactCanvasView.SCROLL_AXIS_Y) lock
        else ExactCanvasView.ScrollAxisLock(node.id, ExactCanvasView.SCROLL_AXIS_Y)
}

/** The finger moved down [by]. Returns what is left of that for the scroll offset of [node]. */
internal fun SceneState.pull(node: SceneNode, by: Float): Float {
    val indicator = indicators.values.find { it.pulled }
    if (indicator?.over ?: 0f == 0f && node.scrollY > scrollStart(node, false)) return by
    if (indicator == null) return if (pullEnded) minOf(by, 0f) else by
    return indicator.pull(by, SystemClock.uptimeMillis())
}

/** The finger lifted. Returns whether it had pulled the indicator out. */
internal fun SceneState.releasePull(canvas: ExactCanvasView): Boolean {
    val (id, indicator) = indicators.entries.find { it.value.pulled } ?: return false
    val node = nodes[id]
    if (indicator.triggers && node?.hearsRefresh == true) ask(canvas, node, indicator) else cancelPull(canvas)
    return indicator.over > 0f
}

internal fun SceneState.cancelPull(canvas: ExactCanvasView) {
    val indicator = indicators.values.find { it.pulled } ?: return
    pullEnded = true
    indicator.goBack(SystemClock.uptimeMillis())
    canvas.invalidate()
}

private fun SceneState.ask(canvas: ExactCanvasView, node: SceneNode, indicator: RefreshIndicator) {
    indicator.waiting = true
    indicator.rest(SystemClock.uptimeMillis(), hidden = !indicator.pulled)
    canvas.commitGesture(node.id, REFRESH, "")
    canvas.invalidate()
}

/** Called for each `refresh` that goes to the app. The result runs once the app has answered. */
internal fun SceneState.refreshSettlement(canvas: ExactCanvasView, id: Int, wireKind: Int): (() -> Unit)? {
    if (wireKind != REFRESH) return null
    val indicator = indicators[id] ?: return null
    return {
        indicator.waiting = false
        showRefreshing()
        canvas.invalidate()
    }
}

/** Gives each scroller the indicator that the app asks for. */
internal fun SceneState.showRefreshing() {
    val now = SystemClock.uptimeMillis()
    indicators.entries.removeAll { nodes[it.key]?.generation != it.value.generation }
    for (id in scrollableIds) {
        val node = nodes[id] ?: continue
        val shown = indicatorOf(node)
        if (node.flags and FLAG_REFRESHING == 0) {
            if (shown?.rests == true && !shown.waiting) shown.shrink(now)
        } else if (shown?.rests != true) {
            val indicator = indicate(node)
            indicator.rest(now, hidden = !indicator.pulled)
        }
    }
}

/** How much of the scroller the system bars and a cutout cover, in dp from its top, if that is known. */
private fun ExactCanvasView.coveredTop(scene: SceneState, node: SceneNode): Float? {
    val insets = rootWindowInsets ?: return null
    val place = FieldPlacement()
    if (!place.resolve(scene, node, renderRootOverride, density, ::restingTransform)) return null
    val bars = if (Build.VERSION.SDK_INT >= 30) {
        insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout()).top
    } else {
        @Suppress("DEPRECATION")
        maxOf(insets.systemWindowInsetTop, insets.displayCutout?.safeInsetTop ?: 0)
    }
    val origin = IntArray(2)
    getLocationInWindow(origin)
    return ((bars - origin[1]) / density - place.y).coerceAtLeast(0f)
}

/** Returns whether the indicator needs another frame. */
internal fun SceneState.drawRefresh(view: ExactCanvasView, canvas: Canvas, node: SceneNode, w: Float, h: Float): Boolean {
    val indicator = indicatorOf(node) ?: return false
    // Only the canvas that draws the scroller knows its window, and the insets can come after the scene.
    view.coveredTop(this, node)?.let { indicator.inset = it }
    val moving = ValueAnimator.areAnimatorsEnabled()
    val save = canvas.save()
    canvas.clipRect(0f, 0f, w, h)
    val ground = view.primitives.themeState.sheetSurfaceArgb(view.isDarkMode)
    val now = SystemClock.uptimeMillis()
    val shows = indicator.draw(canvas, refreshBrush, w / 2f, view.density, node.textColor, ground, now, moving)
    canvas.restoreToCount(save)
    if (!shows) indicators.remove(node.id)
    return shows && moving && indicator.moves(now)
}

internal fun SceneState.offerRefresh(info: AccessibilityNodeInfo, node: SceneNode) {
    if (canPull(node)) info.addAction(AccessibilityAction(AX_REFRESH, "Refresh"))
}

internal fun SceneState.refreshByAction(canvas: ExactCanvasView, node: SceneNode, action: Int): Boolean {
    if (action != AX_REFRESH || !canPull(node)) return false
    ask(canvas, node, indicate(node))
    return true
}
