package exact.android.app

import exact.android.ExactModuleContext
import java.io.File
import java.nio.ByteBuffer
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicLong
import kotlin.coroutines.suspendCoroutine

/** One session's provider in Rust, `rust_module.rs`. A thread of its own runs one call at a time. */
internal abstract class RustModule(private val slug: String) : AutoCloseable {
    private val provider = AtomicLong()

    // One call runs and the others wait. The thread has the stack that Rust gives to its own, and it
    // frees the provider as it ends, because that can take long. A call that arrives while the session
    // closes can start a second thread, so only one of them takes the provider.
    private val calls = ThreadPoolExecutor(1, 1, 0, TimeUnit.SECONDS, LinkedBlockingQueue()) {
        Thread(null, { it.run(); provider.getAndSet(0).let { own -> if (own != 0L) free(own) } }, slug, 2L shl 20)
    }

    init {
        System.loadLibrary("exact_module_${slug.replace('-', '_')}")
    }

    protected abstract fun open(folder: ByteArray): Long

    /** The encoded result, or null if the provider declined. */
    protected abstract fun invoke(
        provider: Long, operation: ByteArray, arguments: ByteArray, cancelled: ByteBuffer,
    ): ByteArray?

    /** Rust reads the byte while the call runs, so Rust writes it too. */
    protected abstract fun cancel(cancelled: ByteBuffer)
    protected abstract fun free(provider: Long)

    suspend fun call(context: ExactModuleContext, operation: String, arguments: ByteArray): ByteArray {
        val files = checkNotNull(context.androidContext).filesDir
        val cancelled = ByteBuffer.allocateDirect(1)
        context.onStop { cancel(cancelled) }
        return suspendCoroutine { answer ->
            calls.execute {
                answer.resumeWith(runCatching {
                    check(!calls.isShutdown)
                    if (provider.get() == 0L) {
                        provider.set(open(File(files, "modules/$slug").path.encodeToByteArray()))
                    }
                    checkNotNull(invoke(provider.get(), operation.encodeToByteArray(), arguments, cancelled))
                })
            }
        }
    }

    /** The session closes this before it cancels its calls. Those that wait end without running. */
    override fun close() = calls.shutdown()
}
