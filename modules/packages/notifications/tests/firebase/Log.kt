package android.util

object Log {
    val warnings = mutableListOf<String>()
    fun w(tag: String, text: String, error: Throwable? = null) = 0.also { warnings.add(text) }
}
