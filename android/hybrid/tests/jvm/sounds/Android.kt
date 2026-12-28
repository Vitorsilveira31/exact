package exact.android

import android.content.Context
import android.os.Bundle

open class MotionActivity : Context() {
    open fun onCreate(savedInstanceState: Bundle?) = Unit
    open fun onStart() = Unit
    open fun onStop() = Unit
    open fun onDestroy() = Unit
}

class ExactActivity : SoundActivity()

/** The engine's side: the hits of the turns since the last take. */
internal object SoundNative {
    var hits = 0
    /** 1 for a hit and 4 for a loop. */
    var kind: Byte = 1
    /** Whether the engine still counts the voices that it handed over. */
    var counted = 0

    @JvmStatic fun take(handle: Long, now: Long, ended: Boolean): ByteArray? {
        val taken = hits
        hits = 0
        if (ended || now == 0L) counted = 0
        if (now == 0L || taken == 0) return null
        counted += taken
        return ByteArray(56 * taken) { if (it % 56 == 0) kind else 0 }
    }

    @JvmStatic fun files(handle: Long) = arrayOf("assets/kick.wav")
}

/** A library that refuses a handle it did not give or has closed. */
internal object SoundOutput {
    var live = 0L
    var opened = 0
    var starts = 0
    var streaming = false
    var voices = 0
    var refuses = false
    var failed = false

    private fun check(output: Long) = check(output != 0L && output == live) { "a dead sound handle" }

    @JvmStatic fun open(files: Array<ByteArray>): Long {
        check(live == 0L && files.single().size == 3)
        opened += 1
        live = 7
        return live
    }
    @JvmStatic fun start(output: Long, usage: Int) {
        check(output)
        check(!streaming)
        starts += 1
        if (refuses) throw IllegalStateException("no device")
        failed = false
        streaming = true
    }
    @JvmStatic fun send(output: Long, operations: ByteArray): Boolean {
        check(output)
        voices += operations.size / 56
        return true
    }
    @JvmStatic fun busy(output: Long): Boolean { check(output); return voices > 0 }
    @JvmStatic fun failed(output: Long): Boolean { check(output); return failed }
    @JvmStatic fun dropped(output: Long): Int { check(output); return 0 }
    @JvmStatic fun stop(output: Long) {
        check(output)
        streaming = false
        voices = 0
    }
    @JvmStatic fun close(output: Long) {
        check(output)
        check(!streaming)
        live = 0
    }
}
