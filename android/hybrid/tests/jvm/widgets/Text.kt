package android.text

interface Spanned {
    companion object { const val SPAN_INCLUSIVE_INCLUSIVE = 18 }
}

class SpannableString(private val text: String) : CharSequence by text {
    fun setSpan(span: Any, start: Int, end: Int, flags: Int) = Unit
    override fun toString() = text
}
