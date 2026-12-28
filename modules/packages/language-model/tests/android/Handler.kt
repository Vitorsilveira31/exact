package android.os

class Looper {
    companion object {
        private val main = Looper()
        fun getMainLooper() = main
        fun myLooper() = main
    }
}

class Handler(looper: Looper) {
    fun post(task: Runnable): Boolean {
        task.run()
        return true
    }
    fun postDelayed(task: Runnable, delay: Long): Boolean = error("Unexpected timer")
    fun removeCallbacks(task: Runnable) {}
}
