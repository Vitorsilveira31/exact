package android.content

import android.database.Cursor
import android.net.Uri

open class Context {
    val contentResolver = ContentResolver()
}

class Intent(val action: String, val data: Uri? = null) {
    companion object {
        const val ACTION_PICK = "android.intent.action.PICK"
        const val EXTRA_ALLOW_MULTIPLE = "android.intent.extra.ALLOW_MULTIPLE"
    }

    val extras = mutableMapOf<String, Any>()
    fun putExtra(name: String, value: Boolean) = apply { extras[name] = value }
    fun putStringArrayListExtra(name: String, value: ArrayList<String>) = apply { extras[name] = value }
}

class ContentResolver {
    var rows: Cursor? = null

    /** A session of the Android 17 picker refuses a selection. */
    fun query(uri: Uri, columns: Array<String>?, selection: String?, values: Array<String>?, order: String?): Cursor? {
        check(uri.name == "picked" && selection == null && values == null)
        return rows
    }
}
