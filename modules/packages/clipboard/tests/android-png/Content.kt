package android.content

import android.content.res.AssetManager
import android.database.Cursor
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.os.PersistableBundle
import java.io.File

abstract class Context {
    abstract val applicationContext: Context
    abstract val packageName: String
    abstract val contentResolver: ContentResolver
    abstract val cacheDir: File
    abstract val filesDir: File
    abstract val assets: AssetManager
    abstract fun <T> getSystemService(type: Class<T>): T
}

class ContentResolver

class ContentValues

abstract class ContentProvider {
    var context: Context? = null
    abstract fun onCreate(): Boolean
    abstract fun getType(uri: Uri): String?
    abstract fun query(
        uri: Uri, projection: Array<String>?, selection: String?, selectionArgs: Array<String>?, sortOrder: String?,
    ): Cursor?
    abstract fun insert(uri: Uri, values: ContentValues?): Uri?
    abstract fun update(uri: Uri, values: ContentValues?, where: String?, args: Array<String>?): Int
    abstract fun delete(uri: Uri, where: String?, args: Array<String>?): Int
    open fun openFile(uri: Uri, mode: String): ParcelFileDescriptor? = null
}

class ClipboardManager {
    var clip: ClipData? = null
    var refuses = false

    fun setPrimaryClip(value: ClipData) {
        if (refuses) throw SecurityException("The system refused the clip")
        clip = value
    }
}

class ClipDescription {
    var extras: PersistableBundle? = null
}

class ClipData private constructor(private val item: Item) {
    class Item(val text: CharSequence?, val htmlText: String?, val uri: Uri?)

    val description = ClipDescription()
    fun getItemAt(index: Int) = listOf(item)[index]

    companion object {
        @JvmStatic
        fun newPlainText(label: CharSequence, text: CharSequence) = ClipData(Item(text, null, null))

        @JvmStatic
        fun newUri(resolver: ContentResolver, label: CharSequence, uri: Uri) = ClipData(Item(null, null, uri))
    }
}
