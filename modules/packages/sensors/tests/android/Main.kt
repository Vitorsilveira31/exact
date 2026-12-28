package android.os

object Build {
    object VERSION { @JvmField var SDK_INT = 36 }
}

class Looper {
    companion object {
        private val main = Looper()
        fun getMainLooper() = main
        fun myLooper() = main
    }
}

/** The test's thread is the main thread. */
class Handler(looper: Looper) {
    companion object {
        private val pending = ArrayDeque<Runnable>()
        fun drain() {
            while (pending.isNotEmpty()) pending.removeFirst().run()
        }
    }
    fun post(task: Runnable): Boolean = pending.add(task)
    fun postDelayed(task: Runnable, delay: Long): Boolean = error("Unexpected delay")
    fun removeCallbacks(task: Runnable) = Unit
    fun removeCallbacksAndMessages(token: Any?) = Unit
}
