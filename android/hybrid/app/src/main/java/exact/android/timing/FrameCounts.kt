package exact.android

import android.annotation.TargetApi
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.view.FrameMetrics
import android.view.Window

internal const val FRAME_COUNTS = true

internal object FrameCountNative {
    /** A counter to close, or 0 when the app does not read `exactFrames()`. */
    @JvmStatic external fun open(handle: Long): Long
    @JvmStatic external fun add(counts: Long, updates: Int, late: Int)
    @JvmStatic external fun close(counts: Long)
    @JvmStatic external fun refresh(handle: Long, nowMs: Long): Boolean
}

/**
 * Counts the window's updates. Android keeps few reports for a busy listener and drops the rest, so
 * the listener has a thread of its own.
 */
@TargetApi(31)
internal class FrameCounter(private val window: Window, private var counts: Long) :
    Window.OnFrameMetricsAvailableListener {
    private val thread = HandlerThread("exact-frame-counts").apply { start() }
    private val handler = Handler(thread.looper)

    init {
        window.addOnFrameMetricsAvailableListener(this, handler)
    }

    override fun onFrameMetricsAvailable(window: Window, metrics: FrameMetrics, dropped: Int) {
        if (counts == 0L) return
        val late = metrics.getMetric(FrameMetrics.TOTAL_DURATION) > metrics.getMetric(FrameMetrics.DEADLINE)
        // Whether a dropped report was late is unknown. It still was an update.
        FrameCountNative.add(counts, 1 + dropped, if (late) 1 else 0)
    }

    fun stop() {
        window.removeOnFrameMetricsAvailableListener(this)
        // A report can still be on its way to this thread.
        handler.post {
            FrameCountNative.close(counts)
            counts = 0L
        }
        thread.quitSafely()
    }
}

/** `FrameMetrics.DEADLINE` needs API 31. On an older system both counts stay 0. */
open class FrameCountActivity : PageActivity() {
    private var counter: FrameCounter? = null
    private lateinit var refresh: () -> Unit

    internal fun bindFrameCounts(owner: OwnerGate, handle: () -> Long, nowMs: () -> Long, drain: () -> Unit) {
        refresh = {
            owner.execute {
                val h = handle()
                if (h != 0L && FrameCountNative.refresh(h, nowMs())) drain()
            }
        }
    }

    /** Called on the owner before the session's first drain, so the first content is counted. */
    internal fun countFrames(handle: Long) {
        val counts = if (Build.VERSION.SDK_INT >= 31) FrameCountNative.open(handle) else 0L
        if (counts == 0L) return
        runOnUiThread {
            if (isDestroyed) FrameCountNative.close(counts) else counter = FrameCounter(window, counts)
        }
    }

    // The counts change before the page does, so a task on visibilityState reads the new ones.
    override fun onStart() {
        if (counter != null) refresh()
        super.onStart()
    }

    override fun onStop() {
        if (counter != null) refresh()
        super.onStop()
    }

    override fun onDestroy() {
        counter?.stop()
        counter = null
        super.onDestroy()
    }
}
