package exact.android

import android.app.Activity
import android.os.Build
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Stands in for the activity that reports the page's visibility. */
open class PageActivity : Activity() {
    var onPage: () -> Unit = {}

    override fun onStart() = onPage()
    override fun onStop() = onPage()
}

/** Runs the work at once, so the test needs no wait. */
class OwnerGate {
    fun execute(work: () -> Unit) = work()
}

/** Reports of the platform reach the app through the packaged activity and the engine. */
object FrameCountsTest {
    private class Opened(plan: ByteArray) {
        private val waker = object : AuthFenceWaker {
            override fun onAuthFenceWake() {}
        }
        private val app = Native.appCreate(plan)
        private val session = Native.createInApp(
            app, 1, true, false, "/", null, null, 390f, 844f, 16f, 0f, 0f, 0f, 0f, true, Measurer, waker,
        )
        val activity = FrameCountActivity()
        val window get() = activity.window

        /** The counts that the app drew since the last look. */
        private var drawn = ""

        init {
            activity.bindFrameCounts(OwnerGate(), { session }, { 10L }, ::drain)
            activity.countFrames(session)
            looked()
        }

        private fun drain() {
            while (true) {
                val bytes = Native.takeDelta(session) ?: return
                val delta = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
                check(Native.acknowledgeDelta(session, Native.inFlightSeq(session), delta.long, delta.int))
                drawn += Regex("\\d+ of \\d+").findAll(String(bytes, Charsets.ISO_8859_1)).joinToString("") { it.value }
            }
        }

        fun looked(): String {
            drain()
            return drawn.also { drawn = "" }
        }

        fun close() {
            Native.destroy(session)
            Native.appDestroy(app)
        }
    }

    private fun counts(plan: ByteArray) {
        val opened = Opened(plan)
        val window = opened.window
        window.report(total = 9, deadline = 10)
        window.report(total = 10, deadline = 10)
        window.report(total = 11, deadline = 10, dropped = 2)
        window.handler.run()
        check(opened.looked() == "") { "counting drew an update" }

        var before = ""
        opened.activity.onPage = { before = opened.looked() }
        opened.activity.onStop()
        check(before == "1 of 5") { "the page left before the counts changed: $before" }
        opened.activity.onStart()
        check(opened.looked() == "" && before == "") { "counts that did not change drew an update" }

        window.report(total = 11, deadline = 10)
        window.handler.run()
        opened.activity.onStart()
        check(before == "2 of 6") { "the app returned to old counts: $before" }

        val listener = window.listener!!
        window.report(total = 11, deadline = 10)
        opened.activity.onDestroy()
        check(window.listener == null)
        window.handler.run()
        // A report after the counter closed reaches no freed memory.
        listener.onFrameMetricsAvailable(window, android.view.FrameMetrics(11, 10), 0)
        opened.close()
    }

    private fun idle(plan: ByteArray, sdk: Int) {
        Build.VERSION.SDK_INT = sdk
        val opened = Opened(plan)
        check(opened.window.listener == null) { "API $sdk listens" }
        opened.activity.onStop()
        check(opened.looked() == "")
        opened.activity.onDestroy()
        opened.close()
    }

    @JvmStatic
    fun main(args: Array<String>) {
        System.load(args[0])
        val (reads, plain) = args.drop(1).map { File(it).readBytes() }
        counts(reads)
        idle(reads, 29)
        idle(plain, 36)
    }
}
