package android.content

class Context {
    val manager = android.view.accessibility.AccessibilityManager()
    val ime = android.view.inputmethod.InputMethodManager()
    fun <T> getSystemService(type: Class<T>): T? = type.cast(if (type.isInstance(manager)) manager else ime)
}
