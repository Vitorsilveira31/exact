package android.content

class ContentResolver

open class Context {
    val applicationContext get() = this
    val contentResolver = ContentResolver()
}
