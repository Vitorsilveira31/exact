package exact.android

import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.os.PerformanceHintManager
import android.os.Process
import android.os.SystemClock
import android.view.Choreographer
import kotlin.math.ceil

/**
 * Single cancellable timer coordinator for engine `every(...)` / `after(...)`
 * deadlines (mirrors Apple's `Wake.swift`, P9 opt-in link unit, P12 session-scoped).
 *
 * - At most one callback is armed at a time, keyed by `(token, targetAtMs)` so redundant
 *   drains never churn the looper queue.
 * - `onPause()` / `onDestroy()` increment a lifecycle generation and cancel the pending
 *   callback immediately; queued owner-thread wakes from before the pause are rejected by
 *   generation check (`P12`). The session's clock goes on, so a timer that comes due while
 *   the Activity is paused fires once in [onResume].
 * - A frame timer's wake is the display's next frame, and [framed] keeps the display at its
 *   fastest rate while one runs. [FrameHint] keeps the owner thread fast enough for that rate.
 *   Each beat asks for the frame after it: a request made when the turn ends can come too late
 *   for that frame. A turn that outlasts its frame starts the next at once.
 * - Firing dispatches `Native.wakeDeadline` on the single-writer owner thread; recorded
 *   turns always trigger `onDrained()`, while pure refusals log and avoid tight re-arm spins.
 */
internal class DeadlineWake(
    private val context: Context,
    private val owner: OwnerGate,
    private val handleProvider: () -> Long,
    private val elapsedMs: () -> Long,
    private val refreshRate: () -> Float,
    private val onFramed: () -> Unit,
    private val onDrained: () -> Unit,
) {
    // Not the UI looper: a wake there waits for the frame being drawn, and `every(frame)` misses its beat.
    private val thread = HandlerThread("ExactClock").apply { start() }
    private val handler = Handler(thread.looper)
    private val lock = Any()
    private val scratch = DoubleArray(3)
    private var paused: Boolean = false
    private var destroyed: Boolean = false
    private var lifecycleGen: Long = 0L
    private var armedToken: Long = 0L
    private var armedAtMs: Double = Double.NaN
    private var pendingRunnable: Runnable? = null

    // Clock thread only: whether a frame is asked for, when the last came, and the beat that waits for one.
    private var asked: Boolean = false
    private var frameAtUptimeMs: Long = 0L
    private var awaiting: (() -> Unit)? = null
    private val onDisplayFrame = Choreographer.FrameCallback {
        asked = false
        frameAtUptimeMs = SystemClock.uptimeMillis()
        val beat = awaiting
        awaiting = null
        beat?.invoke()
    }

    /** The session that knows the display's frame interval. */
    @Volatile private var pacedHandle: Long = 0L

    /** Whether a frame timer is armed. `onFramed` runs on the owner thread when this changes. */
    @Volatile var framed: Boolean = false
        private set

    /** Open while [framed]. Owner thread only. */
    private var hint: FrameHint? = null

    /** The next deadline query reads the new display's rate. */
    fun onDisplayChanged() {
        pacedHandle = 0L
    }

    /**
     * Query the engine's next deadline on the owner thread and arm or cancel the single
     * delayed wake callback. `scratch` is owner-thread confined.
     */
    fun syncOnOwner(handle: Long) {
        if (handle == 0L) {
            cancel()
            return
        }
        val token = try {
            if (pacedHandle != handle) {
                pacedHandle = handle
                Native.presentFrames(handle, 1000.0 / refreshRate())
            }
            Native.nextDeadline(handle, scratch)
        } catch (_: UnsatisfiedLinkError) {
            0L
        }
        if (token == 0L) {
            cancel()
            return
        }
        val atMs = scratch[1]
        if (!atMs.isFinite()) {
            cancel()
            return
        }
        val onFrame = scratch[2] > 0.0
        // Ask for the frame as soon as it can only be the next one.
        val delayMs = computeDelayMs(scratch[0] - scratch[2] / 2)
        // Another timer can be due first, but an armed frame timer beats within 1/60 s.
        setFramed(onFrame || framed && delayMs <= LONGEST_BEAT_MS)
        if (onFrame) hint?.aim(scratch[2])
        // When an armed wake's target timestamp did not move, keep the existing Handler callback
        // and only refresh its token if an unrelated turn rotated the engine's ClockArm serial.
        // When `atMs` moved or no runnable is pending, schedule a fresh Handler callback.
        synchronized(lock) {
            if (paused || destroyed) {
                clearLocked()
                return
            }
            if (armedAtMs == atMs && pendingRunnable != null) {
                armedToken = token
                return
            }
            clearLocked()
            val gen = lifecycleGen
            val nowUptimeMs = SystemClock.uptimeMillis()
            val fireAtUptimeMs = computeFireAtUptimeMs(nowUptimeMs, delayMs)
            val runnable = Runnable {
                if (onFrame) beat(fireAtUptimeMs) { fire(atMs, gen) } else fire(atMs, gen)
            }
            armedToken = token
            armedAtMs = atMs
            pendingRunnable = runnable
            handler.postAtTime(runnable, fireAtUptimeMs)
        }
    }

    /** Run `turn` now if a frame has come since `fromUptimeMs`, or else on the next one. */
    private fun beat(fromUptimeMs: Long, turn: () -> Unit) {
        val run = {
            askForFrame()
            turn()
        }
        if (frameAtUptimeMs >= fromUptimeMs) {
            run()
        } else {
            awaiting = run
            askForFrame()
        }
    }

    private fun askForFrame() {
        if (asked) return
        asked = true
        Choreographer.getInstance().postFrameCallback(onDisplayFrame)
    }

    /** Cancel any pending wake callback. */
    fun onPause() {
        synchronized(lock) {
            paused = true
            lifecycleGen++
            clearLocked()
        }
    }

    /** Re-arm on the owner thread if a timer is due. */
    fun onResume() {
        val gen: Long
        synchronized(lock) {
            if (destroyed) return
            paused = false
            gen = lifecycleGen
        }
        owner.post {
            if (!isGenerationActive(gen)) return@post
            syncOnOwner(handleProvider())
        }
    }

    /** Permanently cancel any pending wake callback during Activity teardown. */
    fun onDestroy() {
        synchronized(lock) {
            destroyed = true
            paused = true
            lifecycleGen++
            clearLocked()
        }
        thread.quit()
        owner.post {
            hint?.close()
            hint = null
        }
    }

    private fun cancel() {
        synchronized(lock) {
            clearLocked()
        }
        setFramed(false)
    }

    private fun setFramed(value: Boolean) {
        if (framed == value) return
        framed = value
        hint?.close()
        hint = if (value && Build.VERSION.SDK_INT >= 31) FrameHint.open(context, scratch[2]) else null
        onFramed()
    }

    private fun clearLocked() {
        pendingRunnable?.let { handler.removeCallbacks(it) }
        pendingRunnable = null
        armedToken = 0L
        armedAtMs = Double.NaN
    }

    private fun fire(targetAtMs: Double, expectedGen: Long) {
        val token: Long
        synchronized(lock) {
            if (paused || destroyed || lifecycleGen != expectedGen || armedAtMs != targetAtMs) {
                return
            }
            token = armedToken
            pendingRunnable = null
            armedToken = 0L
            armedAtMs = Double.NaN
        }
        if (token == 0L) return
        owner.post {
            if (!isGenerationActive(expectedGen)) return@post
            val h = handleProvider()
            if (h == 0L) return@post
            val began = System.nanoTime()
            val outcome = try {
                Native.wakeDeadline(h, token, elapsedMs())
            } catch (_: UnsatisfiedLinkError) {
                OUTCOME_IGNORED
            }
            when (outcome) {
                OUTCOME_RAN -> {
                    onDrained()
                    hint?.report(System.nanoTime() - began)
                }
                OUTCOME_REFUSED -> {
                    val err = Native.lastError(h)
                    if (err.isNotEmpty()) {
                        android.util.Log.w("Exact", "deadline wake refused: $err")
                    }
                }
                else -> syncOnOwner(h)
            }
        }
    }

    private fun isGenerationActive(expectedGen: Long): Boolean =
        synchronized(lock) { !paused && !destroyed && lifecycleGen == expectedGen }

    internal companion object {
        const val OUTCOME_IGNORED: Int = 0
        const val OUTCOME_RAN: Int = 1
        const val OUTCOME_REFUSED: Int = 2
        const val MAX_DELAY_MS: Long = 86_400_000L
        const val LONGEST_BEAT_MS: Long = 17L

        /** Clamp engine deadline wait into a safe non-negative millisecond delay for `Handler`. */
        fun computeDelayMs(rawDelayMs: Double): Long {
            if (!rawDelayMs.isFinite() || rawDelayMs <= 0.0) return 0L
            return ceil(rawDelayMs).toLong().coerceIn(0L, MAX_DELAY_MS)
        }

        /** Compute `Handler.postAtTime` deadline without signed `Long` overflow. */
        fun computeFireAtUptimeMs(nowUptimeMs: Long, delayMs: Long): Long {
            val clamped = delayMs.coerceIn(0L, MAX_DELAY_MS)
            val headroom = Long.MAX_VALUE - nowUptimeMs.coerceAtLeast(0L)
            return nowUptimeMs + clamped.coerceAtMost(headroom)
        }
    }
}

/**
 * Tells Android how long this thread's turns take and how long they may, so it picks a core and
 * a clock at which they fit. Without it, a thread that is not the UI or render thread stays on a
 * slower core even when each turn outlasts a frame.
 *
 * https://developer.android.com/reference/android/os/PerformanceHintManager
 */
private class FrameHint(private val session: PerformanceHintManager.Session, private var frameMs: Double) {
    /** Follow the display to another frame interval. */
    fun aim(frameMs: Double) {
        if (this.frameMs == frameMs) return
        this.frameMs = frameMs
        session.updateTargetWorkDuration(targetNanos(frameMs))
    }

    fun report(nanos: Long) = session.reportActualWorkDuration(nanos.coerceAtLeast(1L))

    fun close() = session.close()

    companion object {
        // The share of a frame that Android's own renderer aims for. The rest absorbs a late wake.
        private const val SHARE = 0.7

        private fun targetNanos(frameMs: Double): Long = (frameMs * SHARE * 1_000_000).toLong()

        /** For the calling thread, or null on a device without hints. */
        fun open(context: Context, frameMs: Double): FrameHint? =
            context.getSystemService(PerformanceHintManager::class.java)
                ?.createHintSession(intArrayOf(Process.myTid()), targetNanos(frameMs))
                ?.let { FrameHint(it, frameMs) }
    }
}
