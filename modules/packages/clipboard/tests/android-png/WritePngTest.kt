package exact.android

import android.app.Activity
import android.content.ContentValues
import android.database.MatrixCursor
import android.net.Uri
import exact.android.app.Answer
import exact.android.app.GeneratedLocalCalls
import exact.modules.exact_clipboard.ClipboardPictures
import java.awt.image.BufferedImage
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.FileNotFoundException
import java.nio.ByteBuffer
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import java.util.zip.CRC32
import javax.imageio.ImageIO
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private val activity = Activity()
private val folder = File(activity.cacheDir, "exact-clipboard")
private val provider = ClipboardPictures().apply { context = activity }
private val copied get() = activity.clipboard.clip!!.getItemAt(0).uri!!

private fun copy(png: ByteArray, before: (ExactModuleContext) -> Unit = {}): Result<ByteArray> {
    val context = ExactModuleContext(androidContext = activity, postMainHook = { it() }).also(before)
    val answer = CompletableFuture<Result<ByteArray>>()
    val arguments = Answer().apply { list(listOf(Unit), 1) { record(1) { bytes(png) } } }.finish()
    val invoke = suspend {
        GeneratedLocalCalls().invoke(context, "local/@exact/clipboard", "writePng", arguments) { _, _, _, _ -> error("view") }
    }
    invoke.startCoroutine(Continuation(EmptyCoroutineContext) { answer.complete(it) })
    return answer.get(10, TimeUnit.SECONDS)
}

/** Three pixels in a row, and a comment that must not reach another app. */
private fun picture(vararg colors: Int): ByteArray {
    val image = BufferedImage(colors.size, 1, BufferedImage.TYPE_INT_ARGB)
    colors.forEachIndexed { x, color -> image.setRGB(x, 0, color) }
    val png = ByteArrayOutputStream().also { ImageIO.write(image, "png", it) }.toByteArray()
    val chunk = "tEXtComment\u0000$SECRET".toByteArray()
    val crc = CRC32().apply { update(chunk) }.value.toInt()
    val comment = ByteBuffer.allocate(chunk.size + 8).putInt(chunk.size - 4).put(chunk).putInt(crc).array()
    // The comment follows the signature and the header, which take 33 bytes.
    return png.copyOf(33) + comment + png.drop(33)
}

private const val SECRET = "taken at home"

/** What an app reads that a person pastes into. */
private fun pasted(): ByteArray = provider.openFile(copied, "r").file.readBytes()

private fun pixels(png: ByteArray) = ImageIO.read(png.inputStream()).run { List(width) { getRGB(it, 0) } }

private inline fun <reified T> refuses(block: () -> Unit) {
    val refusal = runCatching(block).exceptionOrNull()
    check(refusal is T) { "expected ${T::class.java.name}, not $refusal" }
}

fun main() {
    System.loadLibrary("exact_pkg_clipboard")
    val colors = listOf(0xffff0000.toInt(), 0x8000ff00.toInt(), 0xff0000ff.toInt())

    copy(picture(*colors.toIntArray())).getOrThrow()
    check(copied.authority == "dev.exact.picture.exact-clipboard") { "the clip names $copied" }
    check(pixels(pasted()) == colors) { "pasted ${pixels(pasted())}" }
    check(SECRET !in pasted().decodeToString()) { "the comment reached the other app" }
    check(provider.getType(copied) == "image/png")
    val first = copied
    val row = provider.query(first, null, null, null, null) as MatrixCursor
    check(row.columns.zip(row.rows.single()).toMap()["_size"] == pasted().size.toLong())
    val asked = provider.query(first, arrayOf("_size", "other"), null, null, null) as MatrixCursor
    check(asked.rows.single() == listOf(pasted().size.toLong(), null))

    // No refusal changes the clipboard or leaves a file.
    fun kept(answer: Result<ByteArray>): Throwable {
        check(copied === first && pixels(pasted()) == colors) { "a refused copy changed the clipboard" }
        check(folder.list()!!.size == 1) { "a refused copy left a file" }
        return checkNotNull(answer.exceptionOrNull()) { "expected a refusal" }
    }
    val whole = picture(0xff000000.toInt())
    for (malformed in listOf(byteArrayOf(), "GIF89a".toByteArray(), whole.copyOf(40), whole.copyOf(whole.size - 12))) {
        check((kept(copy(malformed)) as ExactCallFailure).code == "INVALID_PNG")
    }
    check((kept(copy(ByteArray((64 shl 20) + 1))) as ExactCallFailure).code == "PAYLOAD_TOO_LARGE")
    activity.clipboard.refuses = true
    check(kept(copy(whole)) is SecurityException)
    activity.clipboard.refuses = false
    kept(copy(whole) { it.stopped = true })
    kept(copy(whole) { it.retire() })

    // Another module's work under the lock of the app does not hold up a copy.
    synchronized(activity.applicationContext) {
        CompletableFuture.supplyAsync { copy(whole) }.get(10, TimeUnit.SECONDS).getOrThrow()
    }
    check(pixels(pasted()) == listOf(0xff000000.toInt()))
    check(folder.list()!!.size == 1) { "the replaced picture stayed" }
    refuses<FileNotFoundException> { provider.openFile(first, "r") }

    // Another app has only the picture, and only to read.
    refuses<SecurityException> { provider.openFile(copied, "rw") }
    refuses<UnsupportedOperationException> { provider.insert(copied, ContentValues()) }
    refuses<UnsupportedOperationException> { provider.update(copied, null, null, null) }
    refuses<UnsupportedOperationException> { provider.delete(copied, null, null) }
    File(activity.cacheDir, "private.png").writeText("private")
    for (name in listOf("", "..%2Fprivate.png", "private.png")) {
        refuses<FileNotFoundException> { provider.openFile(Uri.parse("content://${copied.authority}/$name"), "r") }
    }
    listOf(activity.cacheDir, activity.filesDir).forEach(File::deleteRecursively)
}
