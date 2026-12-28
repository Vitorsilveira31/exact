package android.os

object Build {
    object VERSION { @JvmField var SDK_INT = 34 }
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

class Bundle() {
    val values = sortedMapOf<String, Any?>()
    constructor(from: Bundle) : this() { values.putAll(from.values) }
    fun putString(key: String, value: String?) { values[key] = value }
    fun putCharSequence(key: String, value: CharSequence?) { values[key] = value }
    fun putBundle(key: String, value: Bundle?) { values[key] = value }
    fun putInt(key: String, value: Int) { values[key] = value }
    fun getInt(key: String) = values[key] as? Int ?: 0
    fun getString(key: String) = values[key] as String?
    override fun toString() = values.toString()
}

class CancellationSignal {
    var isCanceled = false
    fun cancel() { isCanceled = true }
}
