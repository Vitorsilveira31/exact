package exact.android

import android.animation.ValueAnimator
import android.content.Context
import android.os.SystemClock
import android.text.StaticLayout
import android.view.InputDevice
import android.view.MotionEvent
import android.view.animation.PathInterpolator
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.exp
import kotlin.math.sin
import kotlin.math.sqrt

internal const val HOVER_LOOK = true

private const val TAG = 0x29

// hover_flags in scene/tables/motion.json. A border side has one bit from each shift on.
private const val HAS_OPACITY = 1
private const val HAS_SCALE = 2
private const val HAS_BACKGROUND = 4
private const val HAS_INK = 8
private const val OWN_SIDES = 4
private const val INK_SIDES = 8

/** The bit of `textFlags` for a text that has a colour. */
private const val COLORED = 16

/** The curve of a spring in the motion section. */
private const val SPRING = 5

/**
 * What an element looks like while the pointer is over [owner], from `:hover`. Each value replaces
 * the resting one. The text colour comes from [inkOwner], which can be another element around it.
 */
internal class HoverLook(
    private val flags: Int, val owner: Int, val inkOwner: Int,
    val opacity: Float, val scaleX: Float, val scaleY: Float,
    val background: Int, private val sides: IntArray, val ink: Int,
) {
    val fades get() = flags and HAS_OPACITY != 0
    val scales get() = flags and HAS_SCALE != 0
    val fills get() = flags and HAS_BACKGROUND != 0
    val inks get() = flags and HAS_INK != 0

    fun side(at: Int, resting: Int, over: Boolean, inked: Boolean) = when {
        over && flags and (1 shl OWN_SIDES + at) != 0 -> sides[at]
        inked && flags and (1 shl INK_SIDES + at) != 0 -> ink
        else -> resting
    }
}

open class HoverHost : PressHost() {
    internal val hoverLooks = HashMap<SceneNode, HoverLook>()

    internal fun removeHover(node: SceneNode) {
        hoverLooks.remove(node)
    }

    internal fun readHover(node: SceneNode, buf: ByteBuffer) {
        if (buf.get(buf.position()).toInt() != TAG) return removeHover(node)
        buf.get()
        hoverLooks[node] = HoverLook(
            buf.int, buf.int, buf.int, buf.float, buf.float, buf.float, buf.int, IntArray(4) { buf.int }, buf.int,
        )
    }
}

internal fun StaticLayout.showsInk(color: Int) = paint.color == color

/**
 * The parent of the canvas sees the pointer over an editor or a native view too, which lies in front
 * of the element that shows a look.
 */
internal abstract class HoverLayout(context: Context) : NodeViewLayout(context) {
    override fun onInterceptHoverEvent(event: MotionEvent): Boolean {
        pointed(event)
        return super.onInterceptHoverEvent(event)
    }

    override fun dispatchTouchEvent(event: MotionEvent): Boolean {
        pointed(event)
        return super.dispatchTouchEvent(event)
    }

    private fun pointed(event: MotionEvent) {
        if (!event.isFromSource(InputDevice.SOURCE_MOUSE) && !event.isFromSource(InputDevice.SOURCE_STYLUS)) return
        for (i in 0 until childCount) (getChildAt(i) as? ExactCanvasView)?.hover?.pointed(event)
    }
}

/** How far a property has moved to the look: 0 at rest and 1 in the look. A spring can pass both. */
private class Blend {
    var level = 0f
        private set
    private var goal = 0f
    private var from = 0f
    private var since = 0L
    private var span = 0f
    private var curve: ((Float) -> Float)? = null

    val moving get() = curve != null

    fun aim(shown: Boolean, timing: CanvasTiming?, now: Long) {
        val next = if (shown) 1f else 0f
        if (next == goal) return
        goal = next
        from = level
        curve = null
        val seconds = when {
            timing == null -> 0f
            timing.curve == SPRING -> timing.settles()
            // As in CSS, a reversed transition takes only the time that its way back needs.
            else -> timing.duration * abs(goal - from).coerceAtMost(1f)
        }
        span = 1000f * seconds
        since = now + (1000f * (timing?.delay ?: 0f)).toLong()
        if (timing == null || since + span <= now) level = goal else curve = timing.easing()
    }

    fun advance(now: Long, animated: Boolean) {
        val curve = curve ?: return
        when {
            !animated || now >= since + span -> {
                level = goal
                this.curve = null
            }
            now >= since -> level = from + (goal - from) * curve((now - since) / span)
        }
    }

    fun toward(resting: Float, look: Float) = if (level == 1f) look else resting + (look - resting) * level
}

/** The seconds until a spring stays within a thousandth of its end. `p1` to `p3` are stiffness, damping and mass. */
private fun CanvasTiming.settles(): Float {
    val pull = p1 / p3
    val drag = p2 / (2 * p3)
    val rate = if (drag * drag <= pull) drag else drag - sqrt(drag * drag - pull)
    return if (rate > 0f) (7f / rate).coerceAtMost(10f) else 0f
}

private fun CanvasTiming.spring(): (Float) -> Float {
    val span = settles()
    val drag = p2 / (2 * p3)
    val gap = p1 / p3 - drag * drag
    val wave = sqrt(abs(gap)).coerceAtLeast(0.001f)
    return { part ->
        val t = part * span
        val left = if (gap >= 0f) {
            exp(-drag * t) * (cos(wave * t) + drag / wave * sin(wave * t))
        } else {
            val slow = drag - wave
            val fast = drag + wave
            (fast * exp(-slow * t) - slow * exp(-fast * t)) / (fast - slow)
        }
        1f - left
    }
}

private fun CanvasTiming.easing(): (Float) -> Float = when (curve) {
    0 -> { part -> part }
    1 -> PathInterpolator(0.25f, 0.1f, 0.25f, 1f)::getInterpolation
    2 -> PathInterpolator(0.42f, 0f, 1f, 1f)::getInterpolation
    3 -> PathInterpolator(0f, 0f, 0.58f, 1f)::getInterpolation
    4 -> PathInterpolator(0.42f, 0f, 0.58f, 1f)::getInterpolation
    SPRING -> spring()
    else -> PathInterpolator(p1, p2, p3, p4)::getInterpolation
}

/**
 * Shows the look of each element that the pointer is over, and of the elements inside it that take
 * part. A finger has no place to rest, so only a mouse, a trackpad or a stylus shows one.
 *
 * The canvas looks for the element under the pointer again before each frame that it draws, so a row
 * that scrolls under a still pointer takes the look and the row that leaves loses it. The session
 * hears nothing of this.
 *
 * As with a press, the scene keeps the resting values, and hit testing reads those.
 */
internal class HoverFeedback(
    private val view: ExactCanvasView,
    private val scene: SceneState,
    private val nowMs: () -> Long = SystemClock::uptimeMillis,
    private val animatorsEnabled: () -> Boolean = ValueAnimator::areAnimatorsEnabled,
    /** Place the views over the canvas again. The flag tells that an editor changed its paint. */
    private val moved: (Boolean) -> Unit,
) {
    private class Track(val node: SceneNode) {
        // A whole scene hands its node objects out again.
        val id = node.id
        val generation = node.generation
        var over = false
        var inked = false
        val fade = Blend()
        val size = Blend()
        val sample = GestureController.TransformState()
        private var painted = false
        private val resting = IntArray(7)

        val moving get() = fade.moving || size.moving
        val shows get() = over || inked || moving || fade.level != 0f || size.level != 0f

        fun paint(look: HoverLook) = with(node) {
            painted = true
            resting[0] = borderColorTop
            resting[1] = borderColorRight
            resting[2] = borderColorBottom
            resting[3] = borderColorLeft
            resting[4] = bgColor
            resting[5] = textColor
            resting[6] = textFlags
            borderColorTop = look.side(0, borderColorTop, over, inked)
            borderColorRight = look.side(1, borderColorRight, over, inked)
            borderColorBottom = look.side(2, borderColorBottom, over, inked)
            borderColorLeft = look.side(3, borderColorLeft, over, inked)
            if (over && look.fills) bgColor = look.background
            if (inked) {
                textColor = look.ink
                textFlags = textFlags or COLORED
            }
        }

        fun restore() = with(node) {
            if (!painted) return
            painted = false
            borderColorTop = resting[0]
            borderColorRight = resting[1]
            borderColorBottom = resting[2]
            borderColorLeft = resting[3]
            bgColor = resting[4]
            textColor = resting[5]
            textFlags = resting[6]
        }
    }

    private val tracks = HashMap<SceneNode, Track>()
    private val branches = HashSet<SceneNode>()

    /** The elements under the pointer, which is at [x] and [y] on the canvas, or away if [x] is not a number. */
    private var under = emptySet<Int>()
    private var x = Float.NaN
    private var y = Float.NaN
    private val step = Runnable { show() }
    private val leave = Runnable {
        x = Float.NaN
        if (find()) show()
    }

    /** [event] is in the coordinates of the canvas's parent. */
    fun pointed(event: MotionEvent) {
        when (event.actionMasked) {
            // The pointer leaves before a button goes down, and comes back after it lifts.
            MotionEvent.ACTION_HOVER_EXIT, MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                view.removeCallbacks(leave)
                if (!x.isNaN()) view.postDelayed(leave, LEAVE_MS)
            }
            MotionEvent.ACTION_HOVER_ENTER, MotionEvent.ACTION_HOVER_MOVE,
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE -> {
                view.removeCallbacks(leave)
                x = (event.x - view.left) / view.density
                y = (event.y - view.top) / view.density
                if (find()) show()
            }
        }
    }

    fun sceneUpdated() {
        tracks.values.removeAll {
            scene.nodes[it.id] !== it.node || it.node.generation != it.generation || it.node !in scene.hoverLooks
        }
        find(changed = true)
        // The update has placed the views over the canvas by the resting paint.
        if (tracks.isNotEmpty()) showLater()
    }

    fun clear() {
        x = Float.NaN
        under = emptySet()
        tracks.clear()
        view.removeCallbacks(step)
        view.removeCallbacks(leave)
    }

    /** Take up what has moved under the pointer. The views over the canvas cannot move while it draws. */
    fun follow() {
        if (!x.isNaN() && find()) showLater()
    }

    private fun showLater() {
        view.removeCallbacks(step)
        view.postOnAnimation(step)
    }

    /** Whether an element takes or loses its look. The looks themselves can have [changed]. */
    private fun find(changed: Boolean = false): Boolean {
        if (scene.hoverLooks.isEmpty()) return false
        val found = if (x.isNaN()) emptySet() else view.elementsAt(x, y)
        if (found == under && !changed) return false
        under = found
        var turned = false
        for ((node, look) in scene.hoverLooks) {
            val over = look.owner in under
            val inked = look.inks && look.inkOwner in under
            val track = tracks[node] ?: if (over || inked) Track(node).also { tracks[node] = it } else continue
            if (track.over == over && track.inked == inked && !changed) continue
            if (look.inks) dropRuns(node)
            track.over = over
            track.inked = inked
            track.fade.aim(over && look.fades, node.motion?.opacityTiming, nowMs())
            track.size.aim(over && look.scales, node.motion?.timing, nowMs())
            turned = true
        }
        return turned
    }

    /** A paragraph keeps the colours of its runs in one layout. */
    private fun dropRuns(run: SceneNode) {
        if (run.kind != KIND_TEXT) return
        var node = run
        while (true) {
            node = scene.nodes[node.parentId]?.takeIf { it.kind == KIND_TEXT } ?: return
            node.cachedLayout = null
        }
    }

    private fun show() {
        view.removeCallbacks(step)
        val now = nowMs()
        val animated = animatorsEnabled()
        for (track in tracks.values) {
            track.fade.advance(now, animated)
            track.size.advance(now, animated)
        }
        view.withLooks { moved(tracks.keys.any { it.isEditable }) }
        view.invalidate()
        tracks.values.removeAll { !it.shows }
        if (tracks.values.any { it.moving }) view.postOnAnimation(step)
    }

    /** Put the looks on the scene until [endDraw]. */
    fun beginDraw() {
        for (track in tracks.values) {
            val look = scene.hoverLooks[track.node] ?: continue
            track.paint(look)
            // These display lists hold the resting paint. Keep them for after the pointer.
            var node = track.node
            while (branches.add(node)) node = scene.nodes[node.parentId] ?: break
        }
    }

    fun endDraw() {
        for (track in tracks.values) track.restore()
        branches.clear()
    }

    /** True for an element with a look and each box around it, which cannot replay a recorded display list. */
    fun repaints(node: SceneNode) = node in branches

    /** [base] with the look applied, for painting and for the views placed over the canvas. */
    fun visual(id: Int, base: GestureController.TransformState?): GestureController.TransformState? {
        val track = if (tracks.isEmpty()) null else scene.nodes[id]?.let(tracks::get)
        val look = track?.let { scene.hoverLooks[it.node] } ?: return base
        if (track.fade.level == 0f && track.size.level == 0f) return base
        return track.sample.apply {
            tx = base?.tx ?: 0f
            ty = base?.ty ?: 0f
            rotateDeg = base?.rotateDeg ?: 0f
            heightOverride = base?.heightOverride ?: Float.NaN
            scale = track.size.toward(base?.scale ?: 1f, look.scaleX)
            scaleY = track.size.toward(base?.scaleY ?: 1f, look.scaleY)
            opacity = base?.opacity ?: 1f
            opacityOverride = when (track.fade.level) {
                0f -> base?.opacityOverride ?: Float.NaN
                else -> track.fade.toward(base.opacityOr(track.node.opacity), look.opacity).coerceIn(0f, 1f)
            }
        }
    }

    private companion object {
        const val LEAVE_MS = 60L
    }
}

/** The elements that a browser would hover at this point, without the disabled ones. */
private fun ExactCanvasView.elementsAt(x: Float, y: Float): Set<Int> =
    hitTestScene(
        scene, renderRootOverride, ::restingTransform, x, y, nativeViewsEnabled, hiddenReorderRowId(), over = HashSet(),
    ).over!!.filterTo(HashSet()) { scene.nodes[it]?.isDisabled == false }

internal fun hoverFeedback(view: ExactCanvasView, scene: SceneState, moved: (Boolean) -> Unit) =
    HoverFeedback(view, scene, moved = moved)
