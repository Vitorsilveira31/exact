package android.net

class Uri(val text: String) {
    companion object {
        @JvmStatic fun parse(text: String) = Uri(text)
    }
}
