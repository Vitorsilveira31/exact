package exact.android.app

import exact.android.ExactModuleContext
import java.io.File
import java.nio.ByteBuffer
import java.util.concurrent.ArrayBlockingQueue
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit
import kotlin.coroutines.suspendCoroutine

/** One session's provider in Rust, `rust_module.rs`. A thread of its own runs one call at a time. */
internal abstract class RustModule(private val slug: String) : AutoCloseable {
    private var provider = 0L

    // One call runs and 31 wait. The thread has the stack that Rust gives to its own.
    private val calls = object : ThreadPoolExecutor(
        1, 1, 0, TimeUnit.SECONDS, ArrayBlockingQueue(31), { Thread(null, it, slug, 2L shl 20) },
    ) {
        override fun terminated() {
            if (provider != 0L) free(provider)
        }
    }

    protected abstract fun open(folder: ByteArray): Long

    /** The encoded result, or null if the provider declined. */
    protected abstract fun invoke(
        provider: Long, operation: ByteArray, arguments: ByteArray, cancelled: ByteBuffer,
    ): ByteArray?
    protected abstract fun free(provider: Long)

    suspend fun call(context: ExactModuleContext, operation: String, arguments: ByteArray): ByteArray {
        val files = checkNotNull(context.androidContext).filesDir
        val cancelled = ByteBuffer.allocateDirect(1)
        context.onStop { cancelled.put(0, 1) }
        return suspendCoroutine { answer ->
            calls.execute {
                answer.resumeWith(runCatching {
                    if (provider == 0L) {
                        System.loadLibrary("exact_module_${slug.replace('-', '_')}")
                        provider = open(File(files, "modules/$slug").path.encodeToByteArray())
                    }
                    checkNotNull(invoke(provider, operation.encodeToByteArray(), arguments, cancelled))
                })
            }
        }
    }

    /** The calls that wait find themselves cancelled. The last one to end frees the provider. */
    override fun close() = calls.shutdown()
}
