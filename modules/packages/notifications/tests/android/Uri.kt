package android.net

data class Uri(val text: String) {
    companion object { fun parse(text: String) = Uri(text) }
}
