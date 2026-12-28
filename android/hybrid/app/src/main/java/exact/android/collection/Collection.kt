package exact.android

import android.app.AlertDialog
import android.util.Log
import java.io.IOException

internal const val COLLECTION_FILE = "app.collection"
internal const val COLLECTION = COLLECTION_FILE != ""

internal object CollectionNative {
    @JvmStatic external fun bind(app: Long, declaration: ByteArray, files: String)
}

/** Keep the app's records in its own folder, which Android backs up. */
internal fun ExactActivity.bindCollection(app: Long) {
    check(app != 0L) { "A collection requires an Android app session" }
    val declaration = releaseFiles().open(COLLECTION_FILE).use { it.readBytes() }
    CollectionNative.bind(app, declaration, filesDir.path)
}

/** Open a window over the records, or say why the store refused and close the window. */
internal inline fun ExactActivity.openRecords(open: () -> Long): Long = try {
    open()
} catch (failure: IOException) {
    Log.e("Exact", "The app could not read its release files.", failure)
    showRefusal("Could not read the app’s files. Close the app and try again.")
    0L
} catch (refusal: IllegalStateException) {
    Log.e("Exact", "The records did not open.", refusal)
    showRefusal(refusal.message.orEmpty().removePrefix("the session refused the plan: "))
    0L
}

internal fun ExactActivity.showRefusal(why: String) = runOnUiThread {
    if (!isFinishing && !isDestroyed) {
        AlertDialog.Builder(this)
            .setMessage(why)
            .setPositiveButton(android.R.string.ok, null)
            .setOnDismissListener { finish() }
            .show()
    }
}
