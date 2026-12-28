package exact.local.microphone

import android.content.Context
import android.media.AudioRecord
import android.media.AudioRecordingConfiguration
import android.media.MediaRecorder.AudioSource
import exact.android.ExactModuleContext
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit.MILLISECONDS
import java.util.concurrent.TimeUnit.SECONDS
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine
import kotlin.math.abs

data class MicrophoneRead(
    val samples: ByteArray, val sampleRate: Long, val clockMs: Double?, val repeated: Long, val missed: Long,
    val state: String
) {
    val heard get() = FloatArray(samples.size / 4).also {
        ByteBuffer.wrap(samples).order(ByteOrder.LITTLE_ENDIAN).asFloatBuffer().get(it)
    }
}

private class Reply<T>(body: suspend () -> T) {
    private val done = CountDownLatch(1)
    private var result: Result<T>? = null
    init {
        body.startCoroutine(Continuation(EmptyCoroutineContext) {
            result = it
            done.countDown()
        })
    }
    fun get(): T {
        check(done.await(20, SECONDS)) { "No reply" }
        return checkNotNull(result).getOrThrow()
    }
}

private class Session {
    val owner = ExactModuleContext()
    fun call(device: Context = Context()) = ExactModuleContext(androidContext = device, session = owner)
    fun opening(device: Context = Context(), echo: Boolean = false, call: ExactModuleContext = call(device)) =
        Reply { openMicrophone(call, echo) }
    fun open(device: Context = Context(), echo: Boolean = false): AudioRecord {
        val reply = opening(device, echo)
        return AudioRecord.next().also { check(reply.get() == "granted") }
    }
    fun read(overlapMs: Long = 0) = Reply { readMicrophone(call(), overlapMs) }.get()
    fun close() = Reply { closeMicrophone(call()) }.get()
}

private fun block(first: Int = 0, size: Int = 480) = FloatArray(size) { (first + it).toFloat() }

private fun near(value: Double?, expected: Double) =
    check(value != null && abs(value - expected) < 1e-6) { "Expected $expected, got $value" }

fun main() {
    asksAndChooses()
    keepsTimeAndTheEnd()
    pausesAndComesBack()
    letsGo()
    println("MicrophoneTest passed")
}

private fun asksAndChooses() {
    val session = Session()
    check(session.opening(Context(featured = false)).get() == "unavailable")
    val asking = session.call(Context(allowed = false))
    asking.permissions = { names ->
        check(names.single() == "android.permission.RECORD_AUDIO")
        names.associateWith { false }
    }
    check(session.opening(call = asking).get() == "denied")
    check(session.read().state == "closed")

    val plain = session.open()
    check(plain.source == AudioSource.VOICE_RECOGNITION)
    // Opening again changes the source.
    val unprocessed = session.open(Context(plain = "true"))
    check(unprocessed.source == AudioSource.UNPROCESSED)
    plain.awaitRelease()
    val echo = session.open(Context(plain = "true"), echo = true)
    check(echo.source == AudioSource.VOICE_COMMUNICATION)
    unprocessed.awaitRelease()
    check(session.read().samples.isEmpty())
    session.close()
    echo.awaitRelease()

    AudioRecord.busy = true
    check(session.opening().get() == "unavailable")
    AudioRecord.busy = false
    check(session.read().state == "closed")
}

private fun keepsTimeAndTheEnd() {
    val session = Session()
    val record = session.open()
    val none = session.read(50)
    check(none.samples.isEmpty() && none.clockMs == null && none.state == "listening" && none.sampleRate == 48000L)

    // The platform has no time yet, so the last sample was heard about now.
    val before = System.nanoTime() / 1e6
    record.hear(block())
    val after = System.nanoTime() / 1e6
    check(session.read().clockMs!! in before - 10..after - 10)

    // Frame 480 reached the microphone 7 s after the clock's zero.
    record.stamp = 7_000_000_000L to 480L
    record.hear(block(480))
    record.hear(block(960))
    val two = session.read(5)
    check(two.repeated == 240L && two.missed == 0L && two.heard.contentEquals(block(240, 1200)))
    near(two.clockMs, 6995.0)
    // Nothing new repeats nothing.
    check(session.read(5).run { samples.isEmpty() && repeated == 0L && clockMs == null })

    // An app that reads too late gets the last two seconds.
    for (i in 3 until 253) record.hear(block(i * 480))
    val late = session.read(1000)
    check(late.heard.contentEquals(block(253 * 480 - 96000, 96000)) && late.repeated == 0L)
    check(late.missed == 24000L) { "missed ${late.missed}" }
    near(late.clockMs, 7000 + (253 * 480 - 96000 - 480) / 48.0)
    check(session.read().missed == 0L)
    for (overlap in listOf(-1L, 1001L, Long.MAX_VALUE)) check(runCatching { session.read(overlap) }.isFailure)
    session.close()
    record.awaitRelease()
}

private fun pausesAndComesBack() {
    val session = Session()
    val first = session.open()
    // A call takes the microphone. Android then plays silence to this app.
    first.activeRecordingConfiguration = AudioRecordingConfiguration(true)
    first.hear(FloatArray(480))
    check(session.read().state == "paused")
    first.activeRecordingConfiguration = AudioRecordingConfiguration(false)
    check(session.read().state == "listening")

    // The app leaves the screen, and reads there start nothing.
    session.owner.stopped = true
    first.hear(block())
    first.awaitRelease()
    check(session.read().run { state == "paused" && samples.size == 480 * 4 })
    first.stamp = null
    session.owner.stopped = false
    var restarted = System.nanoTime()
    val pause = session.read()
    check(pause.state == "paused" && pause.samples.isEmpty())
    val second = AudioRecord.next()
    second.stamp = 9_000_000_000L to 0L
    second.hear(block())
    val back = session.read(100)
    check(back.repeated == 0L && back.heard.contentEquals(block())) { "an overlap crossed the pause" }
    near(back.clockMs, 9000.0)

    // The route goes away while samples wait. The read that starts again still returns them.
    second.hear(block(480))
    second.hear(FloatArray(0))
    second.awaitRelease()
    while (System.nanoTime() - restarted < 1_000_000_000) Thread.sleep(10)
    restarted = System.nanoTime()
    val kept = session.read(5)
    check(kept.heard.contentEquals(block(240, 720)) && kept.missed == 0L) { "${kept.heard.size} kept, ${kept.missed} missed" }
    near(kept.clockMs, 9005.0)
    val third = AudioRecord.next()
    third.hear(block(7))
    check(session.read(100).run { heard.contentEquals(block(7)) && missed == 0L })

    // Another app takes the microphone.
    AudioRecord.busy = true
    AudioRecord.tried.drainPermits()
    third.hear(FloatArray(0))
    third.awaitRelease()
    // It tries again a second after the last start.
    while (!AudioRecord.tried.tryAcquire(20, MILLISECONDS)) check(session.read().state == "paused")
    check(System.nanoTime() - restarted >= 1_000_000_000)
    AudioRecord.busy = false
    session.close()
    check(session.read().state == "closed")
}

private fun letsGo() {
    val session = Session()
    val other = Session()
    val record = session.open()
    check(other.read().state == "closed")
    // Nothing plays, so the recorder waits in a read.
    session.close()
    record.awaitRelease()
    check(session.read().samples.isEmpty())

    // The call is cancelled while the recorder starts.
    val call = session.call()
    val opening = session.opening(call = call)
    call.close()
    val unwanted = AudioRecord.next()
    opening.get()
    check(session.read().state == "closed")
    unwanted.awaitRelease()

    // The app closes the microphone while the recorder starts.
    val early = session.opening()
    session.close()
    val unread = AudioRecord.next()
    unread.awaitRelease()
    check(unread.reads == 0) { "a closed recorder was read" }
    check(runCatching(early::get).isFailure)

    // A cancelled opening leaves the next one alone.
    val old = session.call()
    val cancelled = session.opening(call = old)
    old.close()
    val wanted = session.opening()
    AudioRecord.next().awaitRelease()
    val current = AudioRecord.next()
    check(runCatching(cancelled::get).isFailure && wanted.get() == "granted")
    current.hear(block())
    check(session.read().run { state == "listening" && heard.contentEquals(block()) })

    // A new opening does not wait for ever.
    current.stuck = true
    check(session.opening().get() == "unavailable")
    current.hear(block())
    current.awaitRelease()

    val last = session.open()
    session.owner.close()
    last.awaitRelease()
}
