package exact.android

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.ImageDecoder
import exact.android.app.Answer
import exact.android.app.GeneratedLocalCalls
import exact.modules.exact_clipboard.ClipboardPictures
import java.awt.image.BufferedImage
import java.io.File
import java.nio.ByteBuffer
import java.nio.file.Files
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import java.util.zip.CRC32
import javax.imageio.ImageIO
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

private val activity = Activity()
private val provider = ClipboardPictures().apply { context = activity }
private val copied get() = activity.clipboard.clip!!.getItemAt(0).uri!!

private fun copy(source: String): Result<ByteArray> {
    val context = ExactModuleContext(androidContext = activity, postMainHook = { it() })
    val answer = CompletableFuture<Result<ByteArray>>()
    val arguments = Answer().apply { list(listOf(Unit), 1) { record(1) { text(source) } } }.finish()
    val invoke = suspend {
        GeneratedLocalCalls().invoke(context, "local/@exact/clipboard", "writeImage", arguments) { _, _, _, _ -> error("view") }
    }
    invoke.startCoroutine(Continuation(EmptyCoroutineContext) { answer.complete(it) })
    return answer.get(10, TimeUnit.SECONDS)
}

/** What an app reads that a person pastes into. */
private fun pasted(): ByteArray = provider.openFile(copied, "r").file.readBytes()

private fun file(root: File, name: String, bytes: ByteArray) =
    File(root, name).apply { parentFile.mkdirs() }.writeBytes(bytes)

/** A PNG whose header alone names its size. */
private fun header(width: Int, height: Int): ByteArray {
    val chunk = ByteBuffer.allocate(17).put("IHDR".toByteArray()).putInt(width).putInt(height).put(byteArrayOf(8, 2, 0, 0, 0))
    val crc = CRC32().apply { update(chunk.array()) }.value.toInt()
    val signature = byteArrayOf(-119, 80, 78, 71, 13, 10, 26, 10)
    return ByteBuffer.allocate(33).put(signature).putInt(13).put(chunk.array()).putInt(crc).array()
}

fun main() {
    System.loadLibrary("exact_pkg_clipboard")
    val fixture = File(System.getProperty("fixtures"), "image/assets")
    val (photo, badge) = listOf("photo.jpg", "badge.png").map { File(fixture, it).readBytes() }
    check("taken at home" in photo.decodeToString() && "private note" in badge.decodeToString())

    for ((root, name) in listOf(
        File(activity.filesDir, "data") to "app:/data/trip/photo.jpg",
        File(activity.cacheDir, "cache") to "app:/cache/photo.jpg",
        File(activity.cacheDir, "tmp") to "app:/tmp/photo.jpg",
    )) {
        file(root, name.split('/', limit = 3).last(), photo)
        copy(name).getOrThrow()
        val picture: BufferedImage = ImageIO.read(pasted().inputStream())
        check(picture.width == 32 && picture.height == 16)
        val (red, blue) = listOf(picture.getRGB(2, 2), picture.getRGB(29, 2))
        check(red shr 16 and 0xff > 0xf0 && blue and 0xff > 0xf0) { "$name: %x %x".format(red, blue) }
        check("taken at home" !in pasted().decodeToString() && "Exif" !in pasted().decodeToString())
    }
    check(provider.getType(copied) == "image/png")
    check(Bitmap.decoded == 0) { "a bitmap was kept" }

    activity.assets.files["app_assets/badge.png"] = badge
    activity.assets.files["app_assets/turned.png"] = File(fixture, "turned.png").readBytes()
    copy("assets/turned.png").getOrThrow()
    val upright = ImageIO.read(pasted().inputStream())
    check(upright.width == 16 && upright.height == 32) { "the picture lies on its side" }
    check(upright.getRGB(8, 2) == 0xffff0000.toInt() && upright.getRGB(8, 29) == 0xff0000ff.toInt())
    copy("./assets/badge.png").getOrThrow()
    check("private note" !in pasted().decodeToString()) { "the comment reached the other app" }
    val kept = pasted()

    val data = File(activity.filesDir, "data")
    file(activity.filesDir, "private.jpg", photo)
    Files.createSymbolicLink(File(data, "link.jpg").toPath(), File(activity.filesDir, "private.jpg").toPath())
    file(data, "notes.txt", "Tea at four".toByteArray())
    file(data, "short.png", badge.copyOf(60))
    file(data, "damaged.png", File(fixture.parentFile, "damaged.png").readBytes())
    file(data, "empty.png", header(0, 1))
    file(data, "huge.png", header(Int.MIN_VALUE, 1))
    file(data, "wide.png", header(64_000_001, 1))
    file(data, "large.jpg", ByteArray((64 shl 20) + 1))
    fun refuses(code: String, vararg sources: String) {
        for (source in sources) {
            val refusal = copy(source).exceptionOrNull()
            check((refusal as? ExactCallFailure)?.code == code) { "$source: expected $code, not $refusal" }
            check(pasted().contentEquals(kept)) { "$source changed the clipboard" }
        }
    }
    refuses(
        "UNREADABLE_SOURCE",
        "", "app:/data/missing.jpg", "app:/data/../private.jpg", "app:/data/link.jpg", "app:/files/private.jpg",
        File(activity.filesDir, "private.jpg").path, "file://${activity.filesDir}/private.jpg",
        "assets/missing.png", "assets/../app_assets/badge.png", "https://example.org/a.png",
    )
    refuses("INVALID_IMAGE", "app:/data/notes.txt", "app:/data/short.png", "app:/data/damaged.png", "app:/data/empty.png", "app:/data/huge.png")
    refuses("PAYLOAD_TOO_LARGE", "app:/data/wide.png", "app:/data/large.jpg")
    ImageDecoder.exhausted = true
    refuses("PAYLOAD_TOO_LARGE", "app:/tmp/photo.jpg")
    check(Bitmap.decoded == 0) { "a refused copy kept a bitmap" }
    listOf(activity.cacheDir, activity.filesDir).forEach(File::deleteRecursively)
}
