package android.os

object Looper {
    fun getMainLooper() = this
    fun myLooper(): Looper? = null
}

class Handler(main: Looper) {
    fun post(run: () -> Unit): Boolean {
        run()
        return true
    }
}
