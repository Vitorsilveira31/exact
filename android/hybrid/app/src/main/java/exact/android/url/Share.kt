package exact.android

import android.content.Intent
import android.util.Log

internal const val SHARE_COMMANDS = true

/** Only the host writes the first field (the scene revision and its node IDs). */
internal fun ExactActivity.share(entry: String, current: () -> Boolean) {
    val (pictures, title, text) = entry.substring(1).split('\u0000', limit = 3)
    val send = Intent(Intent.ACTION_SEND).setType("text/plain")
    if (text.isNotEmpty()) send.putExtra(Intent.EXTRA_TEXT, text)
    if (title.isNotEmpty()) {
        // The first is an email's subject, the second the heading of the sheet.
        send.putExtra(Intent.EXTRA_SUBJECT, title).putExtra(Intent.EXTRA_TITLE, title)
    }
    if (pictures.isNotEmpty()) {
        sharePictures(pictures, send, current)
    } else if (text.isNotEmpty()) {
        showShareSheet(send)
    } else {
        Log.w("Exact", "Share refused. Pass text, a whole URL or a visible element.")
    }
}

internal fun ExactActivity.showShareSheet(send: Intent) {
    try {
        startActivity(Intent.createChooser(send, null))
    } catch (_: RuntimeException) {
        Log.w("Exact", "Android refused the share sheet. Share less content.")
    }
}
