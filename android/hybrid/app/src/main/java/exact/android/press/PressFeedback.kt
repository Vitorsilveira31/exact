package exact.android

import android.animation.ValueAnimator
import android.os.SystemClock
import android.view.ViewConfiguration
import android.view.animation.PathInterpolator
import java.nio.ByteBuffer
import kotlin.math.max
import kotlin.math.roundToInt

internal const val PRESS_FEEDBACK = true

// press_flags in scene/tables/motion.json. An absent opacity or scale is sent as 1.
private const val HAS_OPACITY = 1
private const val OPACITY_ABSOLUTE = 2
private const val HAS_SCALE = 4
private const val HAS_BACKGROUND = 8

/**
 * What a control, or a child that it names, looks like while the control is held, from `:active` or
 * `-exact-press-opacity`. [control] is 0 on the control itself.
 */
internal class PressStyle(
    private val flags: Int, val control: Int, private val opacity: Float, private val scale: Float, private val background: Int,
) {
    val fades get() = flags and HAS_OPACITY != 0
    val scales get() = flags and HAS_SCALE != 0

    /** A control shrinks from the scale that it rests at. A child's scale replaces its own. */
    fun scaleFrom(resting: Float, level: Float) = when {
        !scales -> resting
        control == 0 -> resting * lerp(1f, scale, level)
        else -> lerp(resting, scale, level)
    }

    fun opacityFrom(resting: Float) =
        (if (flags and OPACITY_ABSOLUTE != 0) opacity else resting * opacity).coerceIn(0f, 1f)

    fun backgroundFrom(resting: Int, level: Float) =
        if (flags and HAS_BACKGROUND == 0) resting else mix(resting, background, level)
}

open class PressHost : HitSlopHost() {
    private val pressStyles = HashMap<SceneNode, PressStyle>()

    internal fun pressStyle(node: SceneNode): PressStyle? = pressStyles[node]

    /** The elements that change while [control] is held: itself and the children that it names. */
    internal fun pressedBy(control: SceneNode): List<SceneNode> = pressStyles.mapNotNull { (node, style) ->
        node.takeIf { if (style.control == 0) node === control else style.control == control.id }
    }

    internal fun removePress(node: SceneNode) {
        pressStyles.remove(node)
    }

    internal fun readPress(node: SceneNode, buf: ByteBuffer) {
        val tag = buf.get(buf.position()).toInt()
        val named = tag and 0xF0 == 0x30
        if (!named && tag and 0xF0 != 0x10) return removePress(node)
        buf.get()
        val control = if (named) buf.int else 0
        pressStyles[node] = PressStyle(tag and 0x0F, control, buf.float, buf.float, buf.int)
    }
}

private fun lerp(from: Float, to: Float, level: Float) = if (level >= 1f) to else from + (to - from) * level

/** Blends premultiplied, so a fade from a transparent resting fill never passes through its black. */
private fun mix(from: Int, to: Int, level: Float): Int {
    if (level >= 1f) return to
    val alpha = lerp((from ushr 24).toFloat(), (to ushr 24).toFloat(), level)
    if (alpha <= 0f) return 0
    var out = alpha.roundToInt() shl 24
    for (shift in intArrayOf(16, 8, 0)) {
        val a = (from ushr 24) * ((from ushr shift) and 0xFF).toFloat()
        val b = (to ushr 24) * ((to ushr shift) and 0xFF).toFloat()
        out = out or ((lerp(a, b, level) / alpha).roundToInt().coerceIn(0, 255) shl shift)
    }
    return out
}

/**
 * Plays a control's authored press, on itself and on the children that it names, in place of the
 * ripple. The iOS host uses the same timing:
 * 120 ms ease-out into the pressed look, and the same back out of it once the finger lifts.
 *
 * Unlike UIKit, a tap that lifts sooner reaches the full pressed look before it returns. Inside a scroller the
 * press waits the platform's tap timeout, as the ripple does, so a touch that becomes a scroll
 * shows none. With system animators off the look switches without intermediate frames.
 *
 * The scene keeps the resting values. Only painting sees the pressed ones, so hit testing and
 * accessibility keep the control's resting bounds.
 */
internal class PressFeedback(
    private val view: ExactCanvasView,
    private val scene: SceneState,
    private val nowMs: () -> Long = SystemClock::uptimeMillis,
    private val animatorsEnabled: () -> Boolean = ValueAnimator::areAnimatorsEnabled,
    private val ease: (Float) -> Float = PathInterpolator(0f, 0f, 0.58f, 1f)::getInterpolation,
    private val moved: () -> Unit,
) {
    private inner class Track(val node: SceneNode, val control: SceneNode) {
        // A whole scene hands its node objects out again, so the object may become another control's.
        val id = node.id
        val generation = node.generation
        val controlId = control.id
        val controlGeneration = control.generation
        val sample = GestureController.TransformState()
        var level = 0f
        var painted = false
        var restingBackground = 0
        private var from = 0f
        private var pressAt = 0L
        private var liftAt = Long.MAX_VALUE
        private var lifted = 0f

        private fun eased(now: Long, since: Long) = when {
            now < since -> 0f
            !animatorsEnabled() -> 1f
            else -> ease(((now - since) / DURATION_MS.toFloat()).coerceAtMost(1f))
        }

        private fun pressedLevel(now: Long) = lerp(from, 1f, eased(now, pressAt))

        fun press(at: Long) {
            from = level
            pressAt = at
            liftAt = Long.MAX_VALUE
        }

        fun release(now: Long) {
            pressAt = minOf(pressAt, now)
            liftAt = max(now, pressAt + DURATION_MS)
            lifted = 1f
        }

        fun cancel(now: Long) {
            if (now >= liftAt) return
            lifted = pressedLevel(now)
            liftAt = now
        }

        /** Move to [now] and say when to move again: 0 on the next frame, or [REST] when still. */
        fun advance(now: Long): Long {
            level = if (now < liftAt) pressedLevel(now) else lifted * (1f - eased(now, liftAt))
            return when {
                now < pressAt -> pressAt - now
                now >= liftAt -> if (level > 0f) 0 else REST
                level < 1f -> 0
                liftAt == Long.MAX_VALUE -> REST
                else -> liftAt - now
            }
        }

        fun finished(now: Long) = now >= liftAt && level <= 0f
    }

    private val tracks = ArrayList<Track>()
    private val branches = HashSet<SceneNode>()
    private var held = emptyList<Track>()
    private val host = ViewRippleHost(view)
    private val frames = PressFrames(host, nowMs)
    private val step = Runnable { step() }

    /** An update has placed the views over the canvas by the resting fills. */
    private var stale = false

    /** Start [node]'s press. False leaves the touch to the ripple. */
    fun press(node: SceneNode, hits: CanvasHitResult): Boolean {
        // A paragraph draws its inline controls as text, so they have no box of their own to change.
        if (scene.nodes[node.parentId]?.kind == KIND_TEXT) return false
        val shown = scene.pressedBy(node).filter(::shows)
        if (shown.isEmpty()) return false
        val at = nowMs() + if (hits.canScrollAny(scene)) ViewConfiguration.getTapTimeout() else 0
        held = shown.map { part -> tracks.find { it.node === part } ?: Track(part, node).also(tracks::add) }
        for (track in held) track.press(at)
        advance()
        return true
    }

    /**
     * Glass paints a recorded tint in place of the fill and an opaque gradient covers it, so a pressed
     * fill alone would show nothing.
     */
    private fun shows(node: SceneNode): Boolean {
        val style = scene.pressStyle(node) ?: return false
        val covered = (MATERIAL_BACKDROPS && node.backdrop != null) || scene.gradients.isOpaque(node.id)
        return !covered || style.fades || style.scales
    }

    fun release() = lift { it.release(nowMs()) }

    /** The press became a scroll or a gesture. */
    fun cancel() = lift { it.cancel(nowMs()) }

    private inline fun lift(end: (Track) -> Unit) {
        if (held.isEmpty()) return
        for (track in held) end(track)
        held = emptyList()
        advance()
    }

    /** The control was replaced, disabled, hidden or lost its press style. */
    fun sceneUpdated() {
        if (tracks.isEmpty()) return
        val dropped = tracks.removeAll {
            scene.pressStyle(it.node) == null || scene.nodes[it.id] !== it.node ||
                it.node.generation != it.generation || scene.nodes[it.controlId] !== it.control ||
                !ExactCanvasView.isRippleTargetLive(scene, it.controlId, it.controlGeneration, view.renderRootOverride, released = it !in held)
        }
        if (dropped) {
            held = held.filter { it in tracks }
            place()
            advance()
        }
        stale = tracks.any { it.level > 0f }
        if (!stale) return
        host.removeCallbacks(step)
        host.postOnAnimation(step)
    }

    fun clear() {
        tracks.clear()
        held = emptyList()
        host.removeCallbacks(step)
    }

    private fun step() {
        if (frames.pending(nowMs())) host.postOnAnimation(step) else advance()
    }

    private fun advance() {
        host.removeCallbacks(step)
        val now = nowMs()
        var wait = REST
        var changed = stale
        stale = false
        for (track in tracks) {
            val shown = track.level
            wait = minOf(wait, track.advance(now))
            changed = changed || track.level != shown
        }
        tracks.removeAll { it.finished(now) }
        if (changed) {
            place()
            frames.draw()
        }
        when (wait) {
            0L -> host.postOnAnimation(step)
            REST -> Unit
            else -> host.postDelayed(step, wait)
        }
    }

    /** The views over the canvas read its fills, since a native view paints them behind itself. */
    private fun place() = view.withLooks(moved)

    /** Put the pressed backgrounds on the scene until [endDraw]. */
    fun beginDraw() {
        for (track in tracks) {
            val style = scene.pressStyle(track.node)
            if (style == null || track.level <= 0f) continue
            var node = track.node
            track.painted = true
            track.restingBackground = node.bgColor
            node.bgColor = style.backgroundFrom(node.bgColor, track.level)
            // These display lists hold the resting paint. Keep them for after the press.
            while (branches.add(node)) node = scene.nodes[node.parentId] ?: break
        }
    }

    fun endDraw() {
        for (track in tracks) {
            if (!track.painted) continue
            track.painted = false
            track.node.bgColor = track.restingBackground
        }
        branches.clear()
    }

    /** True for a pressed control and each box around it, which cannot replay a recorded display list. */
    fun repaints(node: SceneNode) = node in branches

    fun forEachPressed(visit: (Int) -> Unit) = tracks.forEach { if (it.level > 0f) visit(it.id) }

    /** [base] with the press applied, for painting and for the views placed over the canvas. */
    fun visual(id: Int, base: GestureController.TransformState?): GestureController.TransformState? {
        if (tracks.isEmpty()) return base
        val track = tracks.find { it.id == id && it.level > 0f } ?: return base
        val style = scene.pressStyle(track.node) ?: return base
        return track.sample.apply {
            tx = base?.tx ?: 0f
            ty = base?.ty ?: 0f
            rotateDeg = base?.rotateDeg ?: 0f
            heightOverride = base?.heightOverride ?: Float.NaN
            scale = style.scaleFrom(base?.scale ?: 1f, track.level)
            scaleY = style.scaleFrom(base?.scaleY ?: 1f, track.level)
            opacity = base?.opacity ?: 1f
            // A running opacity transition already replaces the authored value. The press starts from it.
            val resting = base.opacityOr(track.node.opacity)
            opacityOverride = when {
                style.fades -> lerp(resting, style.opacityFrom(resting), track.level)
                else -> base?.opacityOverride ?: Float.NaN
            }
        }
    }

    private companion object {
        const val DURATION_MS = 120L
        const val REST = Long.MAX_VALUE
    }
}

internal fun pressFeedback(view: ExactCanvasView, scene: SceneState, moved: () -> Unit) =
    PressFeedback(view, scene, moved = moved)
