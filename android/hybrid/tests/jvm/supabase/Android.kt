package android.content

import android.net.Uri
import java.io.ByteArrayInputStream
import java.io.File
import java.io.InputStream

open class Context(root: File) {
    val applicationContext get() = this
    val noBackupFilesDir = File(root, "kept").apply { mkdirs() }
    val cacheDir = File(root, "cache").apply { mkdirs() }
    val contentResolver = ContentResolver()
}

class ContentResolver {
    val photos = mutableMapOf<Uri, ByteArray>()
    fun openInputStream(photo: Uri): InputStream? = photos[photo]?.let(::ByteArrayInputStream)
}

class Intent(val action: String) {
    companion object {
        const val ACTION_OPEN_DOCUMENT = "android.intent.action.OPEN_DOCUMENT"
        const val CATEGORY_OPENABLE = "android.intent.category.OPENABLE"
    }

    var data: Uri? = null
    val asked = mutableListOf<String>()
    fun addCategory(name: String) = apply { asked.add(name) }
    fun setType(type: String) = apply { asked.add(type) }
}
