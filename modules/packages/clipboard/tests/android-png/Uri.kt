package android.net

import java.net.URI

class Uri private constructor(private val address: URI) {
    /** Decoded, as Android gives it. */
    val lastPathSegment: String? get() = address.rawPath.split('/').last().ifEmpty { null }
        ?.let { java.net.URLDecoder.decode(it, "UTF-8") }
    val authority: String? get() = address.authority
    override fun toString() = address.toString()

    companion object {
        @JvmStatic
        fun parse(text: String) = Uri(URI(text))
    }
}
