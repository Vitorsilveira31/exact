package exact.android

import android.content.Context
import android.content.res.AssetFileDescriptor
import android.media.MediaPlayer
import android.net.Uri
import exact.android.images.AppFiles
import java.io.FileDescriptor
import java.io.FileInputStream

/**
 * Follows the moves of one player. Android makes one at a time. Of the moves that come during it, Android
 * makes only the last, if that goes elsewhere.
 */
internal class PlayerMoves {
    /** Where the player is going and where the last move goes, or -1. */
    private var goal = -1
    private var last = -1
    val underWay get() = goal >= 0
    /** Starting before the last move arrives could play from the old position. */
    var waitToStart = false

    fun go(to: Int) {
        last = to
        if (goal < 0) goal = to
    }

    fun arrive() {
        if (goal == last) last = -1
        goal = last
    }

    fun clear() {
        goal = -1
        last = -1
    }
}

/** Gives a new player its source. False means that it may not open this one. */
internal fun MediaPlayer.open(
    context: Context, src: String, bundled: Boolean, types: String, address: (String) -> String,
): Boolean = openSource(
    context, src, bundled, types, address,
    { setDataSource(it.fileDescriptor, it.startOffset, it.length) }, { setDataSource(it) }, { setDataSource(context, it) },
)

/**
 * Opens the `src` of a `video` or an `audio`: a bundled asset, a file in the app's storage or a web address.
 * `types` are the extensions of a bundled asset, as in `.mp4 .m4v`. `address` maps a web address to the server that answers for it.
 */
internal inline fun openSource(
    context: Context,
    src: String,
    bundled: Boolean,
    types: String,
    address: (String) -> String,
    asset: (AssetFileDescriptor) -> Unit,
    stored: (FileDescriptor) -> Unit,
    web: (Uri) -> Unit,
): Boolean {
    if (bundled) {
        val path = normalizeBundledAssetPath(src, types) ?: return false
        context.assets.openFd(path).use(asset)
    } else if (src.startsWith("app:/")) {
        val file = AppFiles.forApp(context.filesDir, context.cacheDir).path(src) ?: return false
        FileInputStream(file.toFile()).use { stored(it.fd) }
    } else {
        val uri = Uri.parse(address(src).trim())
        val scheme = uri.scheme?.lowercase()
        if (scheme != "https" && scheme != "http" || uri.host.isNullOrEmpty()) return false
        web(uri)
    }
    return true
}

internal fun normalizeBundledAssetPath(raw: String, types: String): String? {
    var rel = raw.trim()
    while (rel.startsWith("./")) rel = rel.substring(2)
    while (rel.startsWith("/")) rel = rel.substring(1)
    if (rel.startsWith("assets/")) rel = rel.substring("assets/".length)
    if (rel.isEmpty() || rel.contains('\\')) return null
    if (rel.split('/').any { it.isEmpty() || it.startsWith('.') }) return null
    return if (types.split(' ').any { rel.endsWith(it, ignoreCase = true) }) "app_assets/$rel" else null
}
