package android.content

import android.net.Uri
import android.os.Bundle
import java.io.InputStream
import java.nio.file.Files

class Clip(val items: List<Uri>) {
    val itemCount = items.size
    class Item(val uri: Uri)
    fun getItemAt(index: Int) = Item(items[index])
}

class Intent(val action: String) {
    companion object {
        const val ACTION_PICK = "android.intent.action.PICK"
        const val EXTRA_MIME_TYPES = "types"
    }
    var clipData: Clip? = null
    var data: Uri? = null
    fun resolveActivity(pm: PackageManager) =
        if (if (action == ACTION_PICK) pm.gallery else pm.picker) "handler" else null
    fun setType(value: String) = this
    fun putExtra(name: String, value: Any) = this
}

class PackageManager {
    var picker = true
    var gallery = true
}

class Cursor(private val rows: List<List<Long?>>) : AutoCloseable {
    private var at = -1
    fun moveToFirst() = rows.isNotEmpty().also { at = 0 }
    fun moveToNext() = ++at < rows.size
    fun isNull(index: Int) = rows[at][index] == null
    fun getColumnIndex(column: String) = 0
    fun getLong(index: Int) = rows[at][index] ?: 0L
    override fun close() {}
}

object ContentUris {
    fun withAppendedId(base: Uri, id: Long) = Uri("$base/$id")
}

class ContentResolver {
    companion object {
        const val QUERY_ARG_SQL_SELECTION = "where"
        const val QUERY_ARG_SQL_SELECTION_ARGS = "args"
        const val QUERY_ARG_SQL_SORT_ORDER = "order"
        const val QUERY_ARG_LIMIT = "limit"
    }
    var library = emptyList<List<Long?>>()
    var asked = Bundle()
    /** Returns every row, as Android 10 does for a limit. */
    fun query(uri: Uri, columns: Array<String>, args: Bundle, cancel: Any?): Cursor? {
        asked = args
        return Cursor(library)
    }
    var stream: (Uri) -> InputStream = { it.toString().byteInputStream() }
    fun getType(uri: Uri) = when {
        uri.toString().endsWith("404") -> null
        uri.toString().endsWith("2") -> "video/mp4"
        else -> "image/png"
    }
    fun openInputStream(uri: Uri): InputStream? = stream(uri)
    var declaredSize: Long? = null
    fun query(uri: Uri, columns: Array<String>, where: String?, args: Array<String>?, order: String?): Cursor? =
        declaredSize?.let { Cursor(listOf(listOf(it))) }
}

class Context {
    val allowed = mutableSetOf<String>()
    fun checkSelfPermission(name: String) = if (name in allowed) 0 else -1
    val cacheDir = Files.createTempDirectory("photos").toFile()
    val contentResolver = ContentResolver()
    val packageManager = PackageManager()
}
