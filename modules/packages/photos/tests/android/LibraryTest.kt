package exact.modules.exact_photos

import android.Manifest.permission.READ_EXTERNAL_STORAGE
import android.Manifest.permission.READ_MEDIA_IMAGES
import android.Manifest.permission.READ_MEDIA_VISUAL_USER_SELECTED
import android.content.Context
import android.os.Build
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext
import java.io.File
import java.io.InputStream
import java.io.InterruptedIOException
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import kotlin.coroutines.*

data class LibraryPhoto(val id: String, val takenAt: Double?)
data class PhotoLibrary(val photos: List<LibraryPhoto>, val status: String)

private fun <T> await(call: suspend () -> T): Result<T> {
    val future = CompletableFuture<Result<T>>()
    call.startCoroutine(Continuation(EmptyCoroutineContext) { future.complete(it) })
    return future.get(5, TimeUnit.SECONDS)
}

fun library(expect: (Boolean, String) -> Unit) {
    val app = Context()
    val host = ExactModuleContext(app)
    fun query(limit: Long? = null, after: Double? = null, before: Double? = null) =
        await { queryLibrary(host, after, before, limit) }.getOrThrow()
    fun refusal(id: String) = (await { openPhoto(host, id) }.exceptionOrNull() as? ExactCallFailure)?.code
    fun args() = app.contentResolver.asked.values
    try {
        Build.VERSION.SDK_INT = 35
        app.contentResolver.library = listOf(listOf(9L, 2000L), listOf(8L, 1000L), listOf(7L, null))
        expect(query() == PhotoLibrary(emptyList(), "prompt") && args().isEmpty(), "no press")
        host.dialog = {}
        expect(query() == PhotoLibrary(emptyList(), "denied") && args().isEmpty(), "denied")
        expect(refusal("9") == "PermissionDenied", "no access")

        var name = ""
        host.dialog = { name = it; app.allowed.add(READ_MEDIA_VISUAL_USER_SELECTED) }
        expect(query().status == "limited" && name == READ_MEDIA_IMAGES, "limited")
        app.allowed.clear()
        Build.VERSION.SDK_INT = 32
        host.dialog = { name = it; app.allowed.add(it) }
        expect(query().status == "granted" && name == READ_EXTERNAL_STORAGE, "older permission")
        app.allowed.clear()
        Build.VERSION.SDK_INT = 35

        val all = query()
        expect(all.status == "granted" && all.photos.map { it.takenAt } == listOf(2000.0, 1000.0, null), "capture times")
        expect(args()["where"] == "" && args()["order"] == "datetaken DESC, _id DESC" && args()["limit"] == 50, "newest first")
        val previous = app.contentResolver.asked
        for (limit in listOf(-1L, 0L, 501L, 4294967297L)) {
            val error = await { queryLibrary(host, null, null, limit) }.exceptionOrNull()
            expect((error as? ExactCallFailure)?.code == "InvalidArgument" && app.contentResolver.asked === previous, "limit $limit")
        }
        expect(query(limit = 500) == all, "maximum limit")
        val some = query(limit = 1, after = 999.5, before = 3000.0)
        expect(args()["where"] == "datetaken >= ? AND datetaken < ?" && args()["args"] == listOf("1000.0", "3000.0"), "bounds")
        expect(some.photos.map { it.id } == listOf("9"), "row limit")
        query(after = -1e20, before = 1e20)
        val extremes = args()["args"] as List<*>
        expect(extremes.map { it.toString().toDouble() } == listOf(-1e20, 1e20), "extreme bounds")
        app.contentResolver.library = emptyList()
        expect(query() == PhotoLibrary(emptyList(), "granted"), "empty")

        val opened = await { openPhoto(host, "9") }.getOrThrow()
        val copy = File(app.cacheDir, opened.id.removePrefix("app:/"))
        expect(opened.kind == "image" && runCatching { copy.readText() }.getOrNull() == "content://media/external/images/media/9", "opened")
        for (id in listOf("-1", "404", "../9", "content://settings/secure")) expect(refusal(id) == "NotFound", id)
        expect(refusal("2") == "Unsupported", "unsupported type")
        app.contentResolver.declaredSize = 50L * 1024 * 1024 + 1
        expect(refusal("9") == "TooLarge", "declared size")
        app.contentResolver.declaredSize = null
        app.contentResolver.stream = { throw java.io.FileNotFoundException() }
        expect(refusal("9") == "NotFound", "deleted before the read")
        expect(copy.parentFile?.list()?.size == 1, "no partial copies")
        // The session ends during a read that returns, and during one that the end interrupts.
        for (interrupted in listOf(false, true)) {
            app.contentResolver.stream = { object : InputStream() {
                override fun read(): Int {
                    host.service!!.close()
                    if (interrupted) throw InterruptedIOException()
                    return 0
                }
            } }
            expect(refusal("9") == "Cancelled", "session end, interrupted $interrupted")
            expect(copy.parentFile?.list()?.size == 0, "library cleanup")
            expect(refusal("9") == "Cancelled", "call after the session")
            host.service = null
        }
    } finally {
        host.service?.close()
        app.cacheDir.deleteRecursively()
    }
}
