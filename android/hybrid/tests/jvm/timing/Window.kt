package android.view

import android.os.Handler

class FrameMetrics(private val total: Long, private val deadline: Long) {
    fun getMetric(id: Int) = when (id) {
        TOTAL_DURATION -> total
        DEADLINE -> deadline
        else -> error("metric $id")
    }

    companion object {
        const val TOTAL_DURATION = 8
        const val DEADLINE = 13
    }
}

class Window {
    interface OnFrameMetricsAvailableListener {
        fun onFrameMetricsAvailable(window: Window, metrics: FrameMetrics, dropped: Int)
    }

    var listener: OnFrameMetricsAvailableListener? = null
    lateinit var handler: Handler

    fun addOnFrameMetricsAvailableListener(added: OnFrameMetricsAvailableListener, on: Handler) {
        listener = added
        handler = on
    }

    fun removeOnFrameMetricsAvailableListener(removed: OnFrameMetricsAvailableListener) {
        check(listener === removed)
        listener = null
    }

    /** An update of `total` against `deadline`, after `dropped` updates without a report. */
    fun report(total: Long, deadline: Long, dropped: Int = 0) {
        val to = listener!!
        handler.post { to.onFrameMetricsAvailable(this, FrameMetrics(total, deadline), dropped) }
    }
}
