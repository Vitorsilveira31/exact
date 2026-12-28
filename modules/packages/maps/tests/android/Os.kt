package android.os

class Bundle

object SystemClock {
    var now = 0L
    fun uptimeMillis() = now
}

class Build { object VERSION { @JvmField var SDK_INT = 36 } }

class Looper {
    companion object {
        private val main = Looper()
        fun getMainLooper() = main
        fun myLooper() = main
    }
}

/** The library reports the end of a move from a message. The test decides when that comes. */
class Handler(looper: Looper) {
    companion object {
        private val waiting = ArrayDeque<Runnable>()
        fun later(task: Runnable) { waiting.add(task) }
        fun run() { while (waiting.isNotEmpty()) waiting.removeFirst().run() }
    }

    fun post(task: Runnable): Boolean { task.run(); return true }
    fun postDelayed(task: Runnable, delay: Long): Boolean = error("Unexpected delay")
    fun removeCallbacks(task: Runnable): Unit = error("Unexpected delay")
}
