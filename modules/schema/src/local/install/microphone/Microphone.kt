package exact.local.microphone

import android.Manifest.permission.RECORD_AUDIO
import android.content.Context
import android.content.pm.PackageManager
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioRecord
import android.media.AudioTimestamp
import android.media.MediaRecorder.AudioSource
import android.os.Process
import exact.android.ExactModuleContext
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.coroutines.resume
import kotlin.coroutines.suspendCoroutine

private const val RATE = 48000

private fun ExactModuleContext.microphone() = service(Microphone::class.java) { Microphone() }

suspend fun openMicrophone(context: ExactModuleContext, echoCancellation: Boolean): String {
    val app = checkNotNull(context.androidContext)
    val microphone = context.microphone()
    if (!app.packageManager.hasSystemFeature(PackageManager.FEATURE_MICROPHONE)) return "unavailable"
    val allowed = app.checkSelfPermission(RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED ||
        context.requestPermission(RECORD_AUDIO)
    if (!allowed) return "denied"
    return if (microphone.open(context, source(app, echoCancellation))) "granted" else "unavailable"
}

suspend fun readMicrophone(context: ExactModuleContext, overlapMs: Long) =
    context.microphone().read(context, overlapMs)

suspend fun closeMicrophone(context: ExactModuleContext) = context.microphone().close()

/** Without the echo canceller, the source that Android processes least. */
private fun source(app: Context, echoCancellation: Boolean): Int {
    val plain = app.getSystemService(AudioManager::class.java)
        ?.getProperty(AudioManager.PROPERTY_SUPPORT_AUDIO_SOURCE_UNPROCESSED)
    return when {
        echoCancellation -> AudioSource.VOICE_COMMUNICATION
        plain == "true" -> AudioSource.UNPROCESSED
        else -> AudioSource.VOICE_RECOGNITION
    }
}

/** The last two seconds of samples, on the clock of System.nanoTime(). */
private class Microphone : AutoCloseable {
    private val ring = FloatArray(RATE * 2)
    private var start = 0L
    private var taken = 0L
    private var written = 0L
    private var missed = 0L
    /** When sample zero reached the microphone. */
    private var zeroMs = 0.0
    private var source: Int? = null
    private var tap: Tap? = null
    /** The latest thread, which can still hold a recorder that the app has closed. */
    private var last: Tap? = null
    /** Counts the openings and closings, so that an opening knows whether it is still wanted. */
    private var asked = 0L
    private var retryAt = 0L

    /** Replaces an open microphone, also to change its source. */
    suspend fun open(call: ExactModuleContext, source: Int): Boolean {
        var ask = 0L
        val opened = suspendCoroutine<Boolean> { reply ->
            synchronized(this) {
                close()
                ask = asked
                this.source = source
                listen(call, source, reply::resume)
            }
        }
        synchronized(this) {
            check(ask == asked) { "The microphone was closed" }
            // A cancelled call has no context any more.
            if (!opened || call.androidContext == null) close()
        }
        return opened
    }

    private fun listen(call: ExactModuleContext, source: Int, opened: (Boolean) -> Unit) {
        start = written
        tap = Tap(call, source, last, opened).also(Thread::start)
        last = tap
    }

    @Synchronized fun read(call: ExactModuleContext, overlapMs: Long): MicrophoneRead {
        require(overlapMs in 0..1000)
        val wanted = source ?: return MicrophoneRead(ByteArray(0), 0, null, 0, 0, "closed")
        val now = System.nanoTime()
        val oldest = maxOf(start, written - ring.size)
        val fresh = maxOf(taken, oldest)
        val from = if (fresh < written) maxOf(oldest, fresh - overlapMs * RATE / 1000) else fresh
        val samples = ByteBuffer.allocate((written - from).toInt() * 4).order(ByteOrder.LITTLE_ENDIAN)
        for (i in from until written) samples.putFloat(ring[(i % ring.size).toInt()])
        val read = MicrophoneRead(
            samples = samples.array(), sampleRate = RATE.toLong(),
            clockMs = if (from < written) zeroMs + from * 1000.0 / RATE else null,
            repeated = fresh - from, missed = missed + fresh - taken,
            state = if (tap?.hears() == true) "listening" else "paused"
        )
        taken = written
        missed = 0
        // The device can be busy, so try once a second.
        if (tap == null && !call.stopped && now >= retryAt) {
            retryAt = now + 1_000_000_000
            listen(call, wanted) {}
        }
        return read
    }

    @Synchronized override fun close() {
        asked++
        source = null
        // Ends a read that waits for sound.
        tap?.record?.stop()
        tap = null
        retryAt = 0
        missed = 0
        taken = written
    }

    @Synchronized private fun add(from: Tap, block: FloatArray, count: Int, firstMs: Double): Boolean {
        if (tap !== from) return false
        for (i in 0 until count) ring[((written + i) % ring.size).toInt()] = block[i]
        zeroMs = firstMs - written * 1000.0 / RATE
        written += count
        return true
    }

    /** Whether the app still wants the recorder, which can take a while to start. */
    @Synchronized private fun began(from: Tap, recorder: AudioRecord): Boolean {
        if (tap === from) from.record = recorder
        return tap === from
    }

    @Synchronized private fun ended(ended: Tap) {
        ended.record = null
        if (tap === ended) tap = null
    }

    /** One recorder, from its start until the app closes it, leaves the screen or loses the device. */
    private inner class Tap(
        private val call: ExactModuleContext, private val source: Int, private var before: Tap?,
        private val opened: (Boolean) -> Unit
    ) : Thread("Microphone") {
        /** The recorder while it runs. Only the lock of the microphone guards it. */
        var record: AudioRecord? = null

        /** Android gives an app silence while a call has the microphone. */
        fun hears() = record?.let { it.activeRecordingConfiguration?.isClientSilenced != true } ?: false

        override fun run() {
            Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO)
            // Some devices refuse a second recorder. A broken one must not hold the opening for ever.
            before?.join(1000)
            before = null
            val recorder = runCatching(::begin).getOrNull()
            val began = recorder != null && began(this, recorder)
            if (!began) ended(this)
            opened(began)
            try {
                if (began) hear(checkNotNull(recorder))
            } finally {
                ended(this)
                recorder?.release()
            }
        }

        private fun begin(): AudioRecord {
            val format = AudioFormat.Builder().setSampleRate(RATE).setChannelMask(AudioFormat.CHANNEL_IN_MONO)
                .setEncoding(AudioFormat.ENCODING_PCM_FLOAT).build()
            val least = AudioRecord.getMinBufferSize(RATE, format.channelMask, format.encoding)
            val recorder = AudioRecord.Builder().setAudioSource(source).setAudioFormat(format)
                .setBufferSizeInBytes(maxOf(least, RATE / 5 * 4)).build()
            try {
                recorder.startRecording()
                check(recorder.recordingState == AudioRecord.RECORDSTATE_RECORDING)
            } catch (error: Throwable) {
                recorder.release()
                throw error
            }
            return recorder
        }

        private fun hear(recorder: AudioRecord) {
            val block = FloatArray(RATE / 100)
            val stamp = AudioTimestamp()
            var frames = 0L
            // Android silences an app in the background. The next read on the screen starts again.
            while (!call.stopped) {
                val count = recorder.read(block, 0, block.size, AudioRecord.READ_BLOCKING)
                if (count <= 0) return // The audio service or the route went away.
                val read = recorder.getTimestamp(stamp, AudioTimestamp.TIMEBASE_MONOTONIC)
                if (read != AudioRecord.SUCCESS) {
                    // Until the platform has a time, take the last sample as heard now.
                    stamp.nanoTime = System.nanoTime()
                    stamp.framePosition = frames + count
                }
                val firstMs = stamp.nanoTime / 1e6 + (frames - stamp.framePosition) * 1000.0 / RATE
                if (!add(this, block, count, firstMs)) return
                frames += count
            }
        }
    }
}
