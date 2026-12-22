package exact.android

import android.content.Context
import android.media.MediaPlayer
import android.net.Uri
import exact.android.images.AppFiles
import java.io.FileInputStream

private val BUNDLED_MEDIA = arrayOf(".mp4", ".m4v", ".mp3", ".m4a", ".aac", ".wav", ".flac", ".ogg")

/**
 * Gives a new player the `src` of a `video` or an `audio`: a bundled asset, which `app:/assets/`
 * names too, a file in the app's storage or a web address. False means that no player may open it.
 * `address` maps a web address to the server that answers for it.
 */
internal fun MediaPlayer.open(context: Context, src: String, bundled: Boolean, address: (String) -> String): Boolean {
    if (bundled || src.startsWith("app:/assets/")) {
        val asset = normalizeBundledAssetPath(src.removePrefix("app:")) ?: return false
        context.assets.openFd(asset).use { setDataSource(it.fileDescriptor, it.startOffset, it.length) }
    } else if (src.startsWith("app:/")) {
        val file = AppFiles.forApp(context.filesDir, context.cacheDir).path(src) ?: return false
        FileInputStream(file.toFile()).use { setDataSource(it.fd) }
    } else {
        val uri = Uri.parse(address(src).trim())
        if (uri.scheme?.lowercase() !in arrayOf("https", "http") || uri.host.isNullOrEmpty()) return false
        setDataSource(context, uri)
    }
    return true
}

internal fun normalizeBundledAssetPath(raw: String): String? {
    var rel = raw.trim()
    while (rel.startsWith("./")) rel = rel.substring(2)
    while (rel.startsWith("/")) rel = rel.substring(1)
    if (rel.startsWith("assets/")) rel = rel.substring("assets/".length)
    if (rel.isEmpty() || rel.contains('\\')) return null
    if (rel.split('/').any { it.isEmpty() || it.startsWith('.') }) return null
    return if (BUNDLED_MEDIA.any { rel.endsWith(it, ignoreCase = true) }) "app_assets/$rel" else null
}
