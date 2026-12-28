package android.net

class Uri(private val text: String) {
    val scheme get() = text.substringBefore(':', "").ifEmpty { null }
    override fun toString() = text
}
