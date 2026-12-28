package android.os

object Build {
    object VERSION { @JvmField var SDK_INT = 36 }
}

open class Binder

class Bundle {
    val values = mutableMapOf<String, Any?>()
    fun putString(name: String, value: String) { values[name] = value }
    fun putLong(name: String, value: Long) { values[name] = value }
    fun putBoolean(name: String, value: Boolean) { values[name] = value }
    fun putBinder(name: String, value: Binder) { values[name] = value }
    fun getBinder(name: String) = values[name] as Binder?
    fun getString(name: String) = values[name] as String?
    fun getLong(name: String) = values[name] as Long? ?: 0
    fun getBoolean(name: String) = values[name] == true
}

class Looper {
    companion object {
        private val main = Looper()
        fun getMainLooper() = main
    }
}

/** Keeps the last delayed task. The test decides when it is due. */
class Handler(looper: Looper) {
    companion object { var due: Runnable? = null }

    fun postDelayed(task: Runnable, delay: Long): Boolean { due = task; return true }
    fun removeCallbacksAndMessages(token: Any?) { due = null }
}
