package android.os

class Bundle

class Looper

class HandlerThread(name: String) {
    val looper = Looper()
    fun start() = Unit
    fun quitSafely() = Handler.quit()
}

/** The queue of the one thread that a player starts. The test decides when it runs. */
class Handler(looper: Looper) {
    fun post(event: Runnable) = !quit && queue.add(event)
    fun postAtFrontOfQueue(event: Runnable) = !quit && run { queue.add(0, event); true }
    fun postDelayed(event: Runnable, delay: Long) = !quit && timers.add(SystemClock.now + delay to event)
    fun removeCallbacks(event: Runnable) { timers.removeAll { it.second === event } }

    companion object {
        private val queue = ArrayList<Runnable>()
        private val timers = ArrayList<Pair<Long, Runnable>>()
        private var quit = false

        fun reset() {
            queue.clear()
            timers.clear()
            quit = false
        }

        fun quit() {
            quit = true
            timers.clear()
        }

        fun drain() {
            while (queue.isNotEmpty()) queue.removeAt(0).run()
        }

        fun advance(ms: Long) {
            val until = SystemClock.now + ms
            while (true) {
                val next = timers.filter { it.first <= until }.minByOrNull { it.first } ?: break
                timers.remove(next)
                SystemClock.now = next.first
                next.second.run()
                drain()
            }
            SystemClock.now = until
        }
    }
}

object SystemClock {
    var now = 1L
    @JvmStatic fun uptimeMillis() = now
}
