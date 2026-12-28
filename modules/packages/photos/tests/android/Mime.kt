package android.webkit

object MimeTypeMap {
    fun getSingleton() = this
    fun getExtensionFromMimeType(mime: String): String? = mime.substringAfter('/')
}
