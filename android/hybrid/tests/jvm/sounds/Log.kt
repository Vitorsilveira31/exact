package android.util

object Log {
    val lines = ArrayList<String>()
    @JvmStatic fun w(tag: String, text: String, error: Throwable? = null): Int {
        lines.add(text)
        return 0
    }
}
