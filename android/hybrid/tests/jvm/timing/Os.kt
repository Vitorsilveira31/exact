package android.os

object Build {
    object VERSION {
        @JvmField var SDK_INT = 31
    }
}

/** A thread whose work waits until the test runs it. */
class HandlerThread(name: String) {
    val looper = ArrayDeque<() -> Unit>()

    fun start() {}
    fun quitSafely() {}
}

class Handler(private val looper: ArrayDeque<() -> Unit>) {
    fun post(action: () -> Unit) = looper.add(action)
    fun run() {
        while (looper.isNotEmpty()) looper.removeFirst()()
    }
}
