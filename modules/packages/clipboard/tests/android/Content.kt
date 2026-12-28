package android.content

abstract class Context {
    abstract fun <T> getSystemService(type: Class<T>): T
}

class ClipboardManager {
    var clip: ClipData? = null
    var reads = 0

    /** The system tells the person about a read by another app. The real call waits for the system's process. */
    val primaryClip: ClipData?
        get() {
            check(Thread.currentThread().name != "main") { "read on the main thread" }
            reads += 1
            return clip
        }
}

class ClipData(private vararg val items: Item) {
    class Item(val text: CharSequence? = null, val uri: android.net.Uri? = null) {
        fun coerceToText(context: Context): CharSequence = error("opened another app's provider")
    }

    val itemCount get() = items.size
    fun getItemAt(index: Int) = items[index]
}
