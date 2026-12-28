package exact.android

import android.app.Activity
import android.os.SystemClock
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit

/** Drive one ordinary, non-presenting operation at a time through ExactLocalCalls. */
internal class ModuleRun(activity: Activity, private val handle: Long) : AutoCloseable {
    private val owner = OwnerGate("Module owner")
    private val calls = localCallHost(activity)

    init {
        calls.restoreRequests(null)
        calls.stopCalls(false)
        calls.resumeCalls()
    }

    // RustRender has acknowledged the pending scene. Wait for the worker's
    // JNI completion on the owner before the test thread reads the next scene.
    fun reply() {
        val completed = CountDownLatch(1)
        checkNotNull(owner.submitSync {
            runCatching {
                check(Native.inFlightSeq(handle) == 0L)
                calls.drainCalls(handle, owner, { handle }, { SystemClock.uptimeMillis() }, false) {
                    completed.countDown()
                }
            }
        }).getOrThrow()
        check(completed.await(25, TimeUnit.SECONDS)) { "No local module response" }
    }

    override fun close() {
        calls.pauseCalls()
        calls.stopCalls(true)
        calls.closeCalls()
        // RustRender destroys the handle after exerciseModule returns, including
        // on a timeout. No previously queued owner task may race teardown.
        val closed = CountDownLatch(1)
        owner.close { closed.countDown() }
        closed.await()
    }
}
