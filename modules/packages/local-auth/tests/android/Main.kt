package android.os

object Build {
    object VERSION { @JvmField var SDK_INT = 30 }
    object VERSION_CODES { const val R = 30 }
}

class CancellationSignal {
    var isCanceled = false
        private set
    fun cancel() { isCanceled = true }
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
    fun post(task: Runnable): Boolean { task.run(); return true }
    fun postDelayed(task: Runnable, delay: Long): Boolean = error("Unexpected timer")
    fun removeCallbacks(task: Runnable) = Unit
    fun removeCallbacksAndMessages(token: Any?) = Unit
}
