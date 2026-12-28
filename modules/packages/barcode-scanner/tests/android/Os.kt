package android.os

class Bundle

object SystemClock {
    var now = 0L
    fun uptimeMillis() = now
}

class Looper {
    companion object {
        private val main = Looper()
        fun getMainLooper() = main
        fun myLooper() = main
    }
}

class HandlerThread(name: String) {
    companion object { var running = 0 }

    val looper = Looper()
    fun start() { running++ }
    fun quitSafely(): Boolean { running--; return true }
}

/** Nothing waits in this test. */
class Handler(looper: Looper) {
    fun post(task: Runnable): Boolean { task.run(); return true }
    fun postDelayed(task: Runnable, delay: Long): Boolean = error("Unexpected delay")
    fun removeCallbacks(task: Runnable): Unit = error("Unexpected delay")
}
