package exact.android

import android.graphics.DashPathEffect
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path
import android.graphics.PathMeasure
import android.util.Log
import android.view.animation.PathInterpolator
import java.nio.ByteBuffer
import kotlin.math.abs

internal const val BOUND_DASHES = true

/** What one part of an `svg` binds of its dashes, as the `EXVC` tail carries it. No lengths are a solid stroke. */
internal class BoundDashes(val offset: Float, val lengths: FloatArray)

internal fun readBoundDashes(buf: ByteBuffer): BoundDashes {
    check(buf.remaining() >= 8) { "truncated EXVC dash values" }
    val offset = buf.float
    val count = buf.int
    check(count >= 0 && count <= buf.remaining() / 4) {
        "truncated EXVC dashes: count=$count remaining=${buf.remaining()}"
    }
    return BoundDashes(offset, FloatArray(count) { buf.float })
}

/** The dashes of a shape in a record whose list, offset or outline comes from state. */
internal class LiveDashes(val lengths: FloatArray, val offset: Float) {
    var listBound = false

    /** The part of the drawing that binds the offset, or -1. */
    var offsetSite = -1

    /** The length of the outline in the unit of the dashes (SVG 2 §9.6.1), or 0 for user units. */
    var units = 0f

    /** How a changed offset moves to its new value. */
    var timing: DashTiming? = null

    /** Whether the log names this stroke as one of too many dashes. */
    var reported = false

    fun bind(offset: Boolean, site: Int) {
        if (offset) offsetSite = site else listBound = true
    }
}

/** A `transition` in seconds. No [curve] is linear. */
internal class DashTiming(val duration: Float, val delay: Float, val curve: PathInterpolator?)

internal fun liveDashes(lengths: FloatArray, offset: Float) = LiveDashes(lengths, offset)

/** The table that ends a record with a `pathLength` on such a shape. */
internal fun readPathLengths(record: ByteBuffer, dashes: (Int) -> LiveDashes?) {
    check(record.remaining() >= 2) { "truncated vectors.bin path lengths" }
    val count = record.short.toInt() and 0xFFFF
    check(record.remaining() >= count * 6) { "truncated vectors.bin path lengths: $count" }
    repeat(count) {
        val node = record.short.toInt() and 0xFFFF
        checkNotNull(dashes(node)) { "vectors.bin path length of a shape without live dashes: $node" }.units = record.float
    }
}

/** The table of the transitions of such shapes, in the numbers of `NativeTiming` in `motion/src/native.rs`. */
internal fun readDashTimings(record: ByteBuffer, dashes: (Int) -> LiveDashes?) {
    check(record.remaining() >= 2) { "truncated vectors.bin transitions" }
    repeat(record.short.toInt() and 0xFFFF) {
        check(record.remaining() >= 12) { "truncated vectors.bin transition" }
        val node = record.short.toInt() and 0xFFFF
        val what = record.get().toInt()
        val curve = record.get().toInt()
        check(what == DASH_OFFSET) { "vectors.bin moves a value that Android does not: $what" }
        val duration = record.float
        val delay = record.float
        val interpolator = when (curve) {
            0 -> null
            1 -> PathInterpolator(0.25f, 0.1f, 0.25f, 1f)
            2 -> PathInterpolator(0.42f, 0f, 1f, 1f)
            3 -> PathInterpolator(0f, 0f, 0.58f, 1f)
            4 -> PathInterpolator(0.42f, 0f, 0.58f, 1f)
            6 -> {
                check(record.remaining() >= 16) { "truncated vectors.bin curve" }
                PathInterpolator(record.float, record.float, record.float, record.float)
            }
            else -> throw IllegalStateException("unknown vectors.bin curve: $curve")
        }
        checkNotNull(dashes(node)) { "vectors.bin moves missing dashes: $node" }.timing =
            DashTiming(duration, delay, interpolator)
    }
}

internal fun movingDashes(dashes: List<LiveDashes>) = dashes.filter { it.timing != null && it.offsetSite >= 0 }

/** An offset on its way to its next value (CSS Transitions 1 §3). */
private class Glide(
    private val from: Float, val to: Float, val origin: Float, private val share: Float, private val timing: DashTiming,
) {
    /** The scene that started it has not yet said whether it skips transitions. */
    var fresh = true
    var shown = from
        private set
    private var start = -1L
    private var progress = 0f

    fun move(now: Long): Boolean {
        if (start < 0) start = now
        val delay = if (timing.delay < 0f) timing.delay * share else timing.delay
        val time = (now - start) / 1000f - delay
        if (time >= timing.duration * share) return false
        val part = (time / (timing.duration * share)).coerceAtLeast(0f)
        progress = timing.curve?.getInterpolation(part) ?: part
        shown = from + (to - from) * progress
        return true
    }

    /** Whether it still moves at [now]. One that no frame has drawn has not started. */
    fun runs(now: Long) = start < 0 || move(now)

    /** What a change that turns back takes of the full time (CSS Transitions 1 §3.1). */
    fun back() = abs(progress * share + 1f - share).coerceAtMost(1f)
}

/** The dashes of one mounted drawing. A new frame of its values cuts them again. */
internal class DashCuts {
    private class Cut(val effect: DashPathEffect?)

    private val cuts = HashMap<LiveDashes, Cut>()
    private val glides = HashMap<LiveDashes, Glide>()

    /** Goes on from what [last] shows at [time], and returns whether an offset is on its way. */
    fun follow(
        last: DashCuts, time: Long, moving: List<LiveDashes>, was: (Int) -> BoundDashes?, now: (Int) -> BoundDashes?,
    ): Boolean {
        for (dashes in moving) {
            val old = was(dashes.offsetSite)?.offset ?: 0f
            val next = now(dashes.offsetSite)?.offset ?: 0f
            val running = last.glides[dashes]?.takeIf { it.runs(time) }
            if (old == next) {
                if (running != null) glides[dashes] = running
            } else if (old.isFinite() && next.isFinite()) {
                val shown = running?.shown ?: old
                // What shows the new value already has no way to go.
                if (shown == next) continue
                glides[dashes] = if (running != null && next == running.origin) {
                    Glide(shown, next, running.to, running.back(), dashes.timing!!)
                } else {
                    Glide(shown, next, shown, 1f, dashes.timing!!)
                }
            }
        }
        return glides.isNotEmpty()
    }

    /** Keeps the changes that a scene started, or shows them at once if it is [still]. */
    fun settle(still: Boolean) {
        if (still) glides.values.removeAll { it.fresh }
        for (glide in glides.values) glide.fresh = false
    }

    /** Moves the offsets to [now], and returns whether one is still on its way. */
    fun advance(now: Long, animated: Boolean): Boolean {
        cuts.clear()
        glides.values.removeAll { !animated || !it.move(now) }
        return glides.isNotEmpty()
    }

    /** Gives [paint] the dashes as they are now. A stroke of too many is solid. */
    fun dash(paint: Paint, dashes: LiveDashes, outline: Path, now: BoundDashes?) {
        paint.pathEffect = cuts.getOrPut(dashes) { cut(dashes, outline, now) }.effect
    }

    private fun cut(dashes: LiveDashes, outline: Path, now: BoundDashes?): Cut {
        val lengths = if (dashes.listBound) now?.lengths ?: NONE else dashes.lengths
        if (lengths.isEmpty()) return Cut(null)
        val units = dashes.units
        val length = lengthOf(outline)
        // A stroke whose dashes have no length is solid (SVG 2 §13.5.4).
        if (units > 0f && length == 0f) return Cut(null)
        val period = lengths.sum()
        val count = (if (units > 0f) units else length) / period * lengths.size
        if (!(count <= MAX_DASHES)) {
            if (!dashes.reported) {
                Log.w("Exact", "An SVG stroke is drawn solid: its ${count.toInt()} dashes and gaps are more than 1000. Use a longer stroke-dasharray.")
            }
            dashes.reported = true
            return Cut(null)
        }
        // The margin keeps rounding from starting the next dash at the very end of the outline.
        val unit = if (units > 0f) length * 1.00001f / units else 1f
        val offset = if (dashes.offsetSite < 0) dashes.offset else glides[dashes]?.shown ?: now?.offset ?: 0f
        val phase = if (offset.isFinite()) offset % period else 0f
        return Cut(DashPathEffect(FloatArray(lengths.size) { lengths[it] * unit }, phase * unit))
    }

    /** `PathMeasure` flattens a curve to half a unit, so it measures an enlarged one. */
    private fun lengthOf(outline: Path): Float {
        val large = Path()
        outline.transform(Matrix().apply { setScale(LARGE, LARGE) }, large)
        val measure = PathMeasure(large, false)
        var length = 0f
        do length += measure.length while (measure.nextContour())
        return length / LARGE
    }

    private companion object {
        val NONE = FloatArray(0)
        const val LARGE = 64f

        // `RUNTIME_MAX_COMPUTED_DASHES` in `vector/src/record.rs`.
        const val MAX_DASHES = 1_000f
    }
}

// `Moving::DashOffset` in `vector/src/record.rs`.
private const val DASH_OFFSET = 3

internal fun dashCuts() = DashCuts()
