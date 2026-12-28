package exact.modules.exact_share

import android.content.ContentProvider
import android.content.ContentValues
import android.database.Cursor
import android.database.MatrixCursor
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.OpenableColumns
import java.io.File
import java.io.FileNotFoundException

/** The manifest exports nothing: Android gives the chosen app access to one address. */
class SharedPngs : ContentProvider() {
    private fun picture(uri: Uri): File? {
        val app = context!!
        if (uri.scheme != "content" || uri.authority != "${app.packageName}.exact-share") return null
        val name = uri.pathSegments.singleOrNull() ?: return null
        if (!name.matches(Regex("[0-9a-f-]{36}\\.png"))) return null
        val file = File(File(app.cacheDir, "exact-share"), name)
        if (!file.isFile || kotlin.math.abs(System.currentTimeMillis() - file.lastModified()) >= 3_600_000L) return null
        return file
    }

    override fun onCreate() = true
    override fun getType(uri: Uri) = "image/png"

    override fun openFile(uri: Uri, mode: String): ParcelFileDescriptor {
        if (mode != "r") throw SecurityException("The shared picture is read-only")
        return ParcelFileDescriptor.open(picture(uri) ?: throw FileNotFoundException(), ParcelFileDescriptor.MODE_READ_ONLY)
    }

    override fun query(
        uri: Uri, projection: Array<String>?, selection: String?, selectionArgs: Array<String>?, sortOrder: String?,
    ): Cursor {
        val supported = arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE)
        val columns = projection?.filter { it in supported }?.toTypedArray() ?: supported
        val cursor = MatrixCursor(columns)
        val file = picture(uri) ?: return cursor
        if (columns.isNotEmpty()) {
            cursor.addRow(columns.map { if (it == OpenableColumns.SIZE) file.length() else file.name })
        }
        return cursor
    }

    override fun insert(uri: Uri, values: ContentValues?): Uri? = throw UnsupportedOperationException()
    override fun update(uri: Uri, values: ContentValues?, where: String?, args: Array<String>?): Int =
        throw UnsupportedOperationException()
    override fun delete(uri: Uri, where: String?, args: Array<String>?): Int = throw UnsupportedOperationException()
}
