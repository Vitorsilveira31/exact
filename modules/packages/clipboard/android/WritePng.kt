package exact.modules.exact_clipboard

import android.content.ClipData
import android.content.ContentProvider
import android.content.ContentValues
import android.content.Context
import android.database.Cursor
import android.database.MatrixCursor
import android.net.Uri
import android.os.ParcelFileDescriptor
import android.provider.OpenableColumns
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext
import java.io.File
import java.io.FileNotFoundException
import java.util.UUID

private fun pictures(context: Context) = File(context.cacheDir, "exact-clipboard")

/** A clip holds no picture, only the address of one, which [ClipboardPictures] serves. */
internal suspend fun writePng(context: ExactModuleContext, png: ByteArray) {
    val clean = try {
        ExactClipboardSanitizer.sanitizePng(png)
    } catch (refusal: IllegalArgumentException) {
        val reason = refusal.message.orEmpty()
        throw ExactCallFailure(if (reason == "PAYLOAD_TOO_LARGE") reason else "INVALID_PNG", reason)
    }
    val app = checkNotNull(context.androidContext) { "The call has ended" }.applicationContext
    // The app's windows share the folder.
    synchronized(ClipboardPictures::class.java) {
        val folder = pictures(app)
        check(folder.mkdirs() || folder.isDirectory)
        val file = File(folder, "${UUID.randomUUID()}.png")
        var copied = false
        try {
            file.writeBytes(clean)
            val uri = Uri.parse("content://${app.packageName}.exact-clipboard/${file.name}")
            write(context, ClipData.newUri(app.contentResolver, "exact-clipboard-png", uri), null, null)
            copied = true
        } finally {
            // Only the picture on the clipboard stays. Android ends the access to one that is replaced.
            folder.listFiles()?.forEach { if ((it == file) != copied) it.delete() }
        }
    }
}

/** The manifest exports nothing: Android gives the app that a person pastes into access to one address. */
class ClipboardPictures : ContentProvider() {
    private fun picture(uri: Uri): File {
        // A name that is no UUID could lead out of the folder.
        val name = uri.lastPathSegment?.takeIf { it.matches(Regex("[0-9a-f-]{36}\\.png")) }
        return name?.let { File(pictures(context!!), it) }?.takeIf(File::isFile) ?: throw FileNotFoundException()
    }

    override fun onCreate() = true
    override fun getType(uri: Uri) = "image/png"

    override fun openFile(uri: Uri, mode: String): ParcelFileDescriptor {
        if (mode != "r") throw SecurityException("The picture is read-only")
        return ParcelFileDescriptor.open(picture(uri), ParcelFileDescriptor.MODE_READ_ONLY)
    }

    override fun query(
        uri: Uri, projection: Array<String>?, selection: String?, selectionArgs: Array<String>?, sortOrder: String?,
    ): Cursor {
        val file = picture(uri)
        val row = mapOf(OpenableColumns.DISPLAY_NAME to "picture.png", OpenableColumns.SIZE to file.length())
        val columns = projection ?: row.keys.toTypedArray()
        return MatrixCursor(columns).apply { addRow(columns.map(row::get)) }
    }

    override fun insert(uri: Uri, values: ContentValues?): Uri? = throw UnsupportedOperationException()
    override fun update(uri: Uri, values: ContentValues?, where: String?, args: Array<String>?): Int =
        throw UnsupportedOperationException()
    override fun delete(uri: Uri, where: String?, args: Array<String>?): Int = throw UnsupportedOperationException()
}
