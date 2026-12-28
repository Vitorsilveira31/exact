package android.os

object Build {
    object VERSION { @JvmField var SDK_INT = 36 }
    object VERSION_CODES { const val UPSIDE_DOWN_CAKE = 34 }
}

object Process { fun myUid() = 10_001 }

class Looper {
    companion object {
        private val main = Looper()
        fun getMainLooper() = main
        fun myLooper() = main
    }
}

/** The test's thread is the main thread, so only delayed work waits. */
class Handler(looper: Looper) {
    class Timer(val owner: Handler, val task: Runnable, val delay: Long)

    companion object {
        val timers = mutableListOf<Timer>()

        /** Runs what waits for this many milliseconds. */
        fun pass(delay: Long) = timers.filter { it.delay == delay }.forEach { if (timers.remove(it)) it.task.run() }
    }

    fun post(task: Runnable): Boolean { task.run(); return true }
    fun postDelayed(task: Runnable, delay: Long) = timers.add(Timer(this, task, delay))
    fun removeCallbacks(task: Runnable) { timers.removeAll { it.task === task } }
    fun removeCallbacksAndMessages(token: Any?) { timers.removeAll { it.owner === this } }
}
