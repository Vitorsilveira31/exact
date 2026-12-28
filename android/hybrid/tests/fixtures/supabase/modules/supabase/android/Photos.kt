package exact.local.supabase

import java.io.File
import java.io.InputStream
import java.security.MessageDigest

private const val PHOTO_LIMIT = 10 shl 20
private val HEIC_BRANDS = listOf("heic", "heix", "hevc", "hevx", "mif1", "msf1").map { "ftyp$it" }
internal val PHOTO_TYPES =
    mapOf("jpg" to "image/jpeg", "png" to "image/png", "webp" to "image/webp", "heic" to "image/heic")
internal val PHOTO_NAME = Regex("[0-9a-f]{64}\\.(${PHOTO_TYPES.keys.joinToString("|")})")

internal fun photoName(name: String) = name.also { require(it.matches(PHOTO_NAME)) }

private fun extension(start: ByteArray): String {
    val head = start.toString(Charsets.ISO_8859_1)
    return when {
        head.startsWith("\u00ff\u00d8\u00ff") -> "jpg"
        head.startsWith("\u0089PNG\r\n\u001a\n") -> "png"
        head.startsWith("RIFF") && head.endsWith("WEBP") -> "webp"
        head.drop(4) in HEIC_BRANDS -> "heic"
        else -> throw IllegalArgumentException("Not a JPEG, PNG, WebP or HEIC photo")
    }
}

/** Keep a picked photo in `folder` until it is uploaded. Returns the name to upload it by. */
internal fun keepPhoto(folder: File, photo: InputStream): String {
    check(folder.mkdirs() || folder.isDirectory)
    val copy = File.createTempFile("picked", null, folder)
    try {
        val digest = MessageDigest.getInstance("SHA-256")
        copy.outputStream().use { output ->
            val buffer = ByteArray(64 * 1024)
            var size = 0
            while (true) {
                val count = photo.read(buffer)
                if (count < 0) break
                size += count
                require(size <= PHOTO_LIMIT) { "The photo is larger than 10 MiB" }
                digest.update(buffer, 0, count)
                output.write(buffer, 0, count)
            }
        }
        val start = copy.inputStream().use { input -> ByteArray(12).also { input.read(it) } }
        val name = digest.digest().joinToString("") { "%02x".format(it) } + "." + extension(start)
        check(copy.renameTo(File(folder, name)))
        return name
    } finally {
        copy.delete()
    }
}
