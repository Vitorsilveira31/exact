package exact.modules.exact_photos

import android.content.Context
import android.net.Uri
import android.webkit.MimeTypeMap
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext
import java.io.File
import java.util.concurrent.ArrayBlockingQueue
import java.util.concurrent.FutureTask
import java.util.concurrent.RejectedExecutionException
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.coroutines.suspendCoroutine

internal fun cancelled() = ExactCallFailure("Cancelled", "The call ended before it had a photo.")

internal fun photoFiles(context: ExactModuleContext) =
    context.service(PhotoFiles::class.java) { PhotoFiles() }

/**
 * Reads photos away from the main thread. The host can read the app:/tmp URLs of the copies, which
 * live until the session ends.
 */
internal class PhotoFiles : AutoCloseable {
    private val worker = ThreadPoolExecutor(0, 1, 10L, TimeUnit.SECONDS, ArrayBlockingQueue(64))
    private val files = mutableListOf<File>()

    /** Runs [read] after the reads before it. It can ask whether its call is still current. */
    suspend fun <T> run(call: ExactModuleContext, read: (current: () -> Boolean) -> T): T = suspendCoroutine { reply ->
        val retired = AtomicBoolean()
        val current = { !retired.get() && !worker.isShutdown }
        val task = object : FutureTask<Result<T>>({
            // The end of a call can interrupt the read, which then fails in its own way.
            runCatching { read(current) }.recoverCatching { throw if (current()) it else cancelled() }
        }) {
            override fun done() {
                reply.resumeWith(if (isCancelled) Result.failure(cancelled()) else get())
            }
        }
        try {
            worker.execute(task)
        } catch (_: RejectedExecutionException) {
            val busy = ExactCallFailure("Unavailable", "Too many photo reads are waiting.")
            reply.resumeWith(Result.failure(if (current()) busy else cancelled()))
            return@suspendCoroutine
        }
        call.onStop {
            retired.set(true)
            worker.remove(task)
            task.cancel(true)
        }
    }

    suspend fun copy(
        call: ExactModuleContext,
        context: Context,
        policy: ExactPhotoPickPolicy,
        uris: List<Uri>,
    ): List<PhotoAsset> = run(call) { current -> stage(context, policy, uris, current) }

    private fun stage(
        context: Context,
        policy: ExactPhotoPickPolicy,
        uris: List<Uri>,
        current: () -> Boolean,
    ): List<PhotoAsset> {
        val selection = PhotoSelection(context.contentResolver, policy)
        val folder = File(context.cacheDir, "tmp")
        folder.mkdirs()
        val batch = mutableListOf<File>()
        try {
            val assets = uris.map { uri ->
                check(current()) { "Cancelled" }
                val (mime, kind) = selection.inspect(uri)
                val ext = MimeTypeMap.getSingleton().getExtensionFromMimeType(mime) ?: "bin"
                val file = File.createTempFile("picked-", ".$ext", folder)
                batch.add(file)
                selection.copyBounded(uri, file, current)
                PhotoAsset(id = "app:/tmp/${file.name}", kind = kind, path = null)
            }
            synchronized(files) {
                check(current()) { "Cancelled" }
                files.addAll(batch)
            }
            return assets
        } catch (error: Throwable) {
            batch.forEach { it.delete() }
            throw error
        }
    }

    override fun close() {
        worker.shutdownNow().forEach { (it as FutureTask<*>).cancel(false) }
        synchronized(files) {
            files.forEach { it.delete() }
            files.clear()
        }
    }
}
