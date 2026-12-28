package android.net

data class Uri(val text: String) {
    companion object {
        fun parse(text: String) = Uri(text)
        fun encode(text: String): String = java.net.URLEncoder.encode(text, "UTF-8").replace("+", "%20")
    }
}
