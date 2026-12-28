package exact.android

import android.content.Context
import android.media.AudioFormat
import android.media.MediaCodec
import android.media.MediaExtractor
import android.media.MediaFormat
import android.os.Handler
import android.os.Looper
import android.util.Log
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.coroutines.AbstractCoroutineContextElement
import kotlin.coroutines.Continuation
import kotlin.coroutines.ContinuationInterceptor
import kotlin.coroutines.resume
import kotlin.coroutines.startCoroutine
import kotlin.coroutines.suspendCoroutine
import kotlin.math.abs
import kotlin.math.ceil

internal const val PLAYBACK_LEVEL = true
private const val PERIOD_MS = 60

/** What the provider of `playbackLevel` asks of the activity. */
interface ExactPlaybackLevels {
    /** Gives the level of the sound with this `id` until the view stops reading it. */
    suspend fun playbackLevel(context: ExactModuleContext, id: String, emit: suspend (Double) -> Unit): Double
}

/** Starts or goes on with a sound, which wakes the readers. */
internal fun Context.soundRuns() = (this as PlaybackLevelActivity).wake()

/** The sounds that a reader can hear. */
private val ExactAudioHost.playing get() =
    if (onScreen) sounds.values.filter { it.started } else emptyList()

/**
 * Opens the file of a sound on another thread. It does not hold the activity, as an address can take
 * long to answer.
 */
private fun ExactAudioHost.file(sound: ExactAudioHost.Sound): (MediaExtractor) -> Boolean {
    val app = context.applicationContext
    val bundled = sound.bundled
    val src = if (bundled) sound.src.removePrefix("app:") else sound.src
    val served = address(src)
    return { extractor ->
        openSource(
            app, src, bundled, ExactAudioHost.TYPES, { served },
            { extractor.setDataSource(it.fileDescriptor, it.startOffset, it.length) },
            { extractor.setDataSource(it) },
            { extractor.setDataSource(app, it, null) },
        )
    }
}

/** Runs each step of a reader on the main thread, also after `emit`, which comes back on another one. */
private class OnMain(private val main: Handler) :
    AbstractCoroutineContextElement(ContinuationInterceptor), ContinuationInterceptor {
    override fun <T> interceptContinuation(continuation: Continuation<T>) =
        Continuation<T>(continuation.context) { main.post { continuation.resumeWith(it) } }
}

open class PlaybackLevelActivity : ShortcutActivity(), ExactPlaybackLevels {
    private val main = Handler(Looper.getMainLooper())
    private val asleep = ArrayList<Continuation<Unit>>(1)

    internal fun wake() {
        for (reader in asleep) reader.resume(Unit)
        asleep.clear()
    }

    override suspend fun playbackLevel(
        context: ExactModuleContext, id: String, emit: suspend (Double) -> Unit,
    ): Double = suspendCoroutine { done ->
        suspend { read(context, id, emit) }.startCoroutine(Continuation(OnMain(main)) { done.resumeWith(it) })
    }

    /** Looks every 60 ms while the app shows and one of its sounds plays. */
    private suspend fun read(context: ExactModuleContext, id: String, emit: suspend (Double) -> Unit): Double {
        var heard: ExactAudioHost.Sound? = null
        var peaks: SoundPeaks? = null
        var stopped = false
        context.onStop {
            stopped = true
            // Here, as `emit` does not come back after the activity has gone.
            peaks?.stop()
            wake()
        }
        var last = -1.0
        var time = -1
        var moves = 0
        var from = 0
        var still = 0
        while (!stopped) {
            val host = audio
            val sound = host?.playing?.firstOrNull { it.id == id }
            // A pause keeps the peaks and does not end the read of the file. The next element with
            // the same address can play another file.
            val own = sound ?: heard?.takeIf { host?.sounds?.get(it.node) === it }
            if (own !== heard) {
                peaks?.stop()
                peaks = own?.let { SoundPeaks(host!!.file(it)) }
                heard = own
                time = -1
            }
            peaks?.failure?.let { throw it }
            // A player that waits for its file plays on, but its time stands still.
            val now = sound?.player?.currentPosition ?: -1
            still = if (now == time) still + 1 else 0
            // What lies before a jump is not heard. A player that starts again first gives its
            // old time, so the first look at it finds silence.
            if (time < 0) from = now + 10
            else if (now < time || sound != null && sound.moves != moves) from = now
            time = now
            moves = sound?.moves ?: 0
            val level = if (sound == null || !sound.audible || still > 3) 0.0
                else sound.volume * peaks!!.at(from, now, sound.rate).toDouble()
            if (level != last) emit(level)
            last = level
            suspendCoroutine<Unit> { next ->
                if (audio?.playing.isNullOrEmpty()) asleep.add(next)
                else main.postDelayed({ next.resume(Unit) }, PERIOD_MS.toLong())
            }
        }
        return 0.0
    }
}

/**
 * The peaks of a sound's file, one for every 10 ms. A thread decodes the file beside its player, as
 * an app reads what its player sends out only with the permission to record.
 */
internal class SoundPeaks(private val open: (MediaExtractor) -> Boolean) {
    @Volatile var failure: ExactCallFailure? = null
        private set
    @Volatile private var stopped = false
    // The peaks before `count` are complete and do not change any more.
    private var peaks = FloatArray(0)
    @Volatile private var count = 0

    init {
        Thread(::read, "exact-sound-peaks").start()
    }

    fun stop() {
        stopped = true
    }

    /** The highest peak of the 60 ms before a time, or of more of the file at a higher speed. */
    fun at(from: Int, now: Int, rate: Float): Float {
        val end = now / STEP_MS
        val start = end - ceil(PERIOD_MS / STEP_MS * rate).toInt() + 1
        var level = 0f
        for (at in maxOf(start, from / STEP_MS)..minOf(end, count - 1)) {
            level = maxOf(level, peaks[at])
        }
        return minOf(1f, level)
    }

    private fun read() {
        val extractor = MediaExtractor()
        var codec: MediaCodec? = null
        try {
            check(open(extractor))
            if (stopped) return
            val tracks = List(extractor.trackCount, extractor::getTrackFormat)
            val track = tracks.indexOfFirst { it.getString(MediaFormat.KEY_MIME).orEmpty().startsWith("audio/") }
            val format = tracks[track]
            val length = if (format.containsKey(MediaFormat.KEY_DURATION)) format.getLong(MediaFormat.KEY_DURATION) else 0
            if (length !in 1..MAX_US) {
                throw ExactCallFailure("Unavailable", "Only a sound that ends within 10 minutes has a level")
            }
            peaks = FloatArray((length / STEP_US).toInt() + 100)
            extractor.selectTrack(track)
            codec = MediaCodec.createDecoderByType(format.getString(MediaFormat.KEY_MIME)!!)
            codec.configure(format, null, null, 0)
            codec.start()
            decode(extractor, codec)
            count = peaks.size
        } catch (e: Exception) {
            // An address can hold a token, so the log does not name the file.
            val known = e as? ExactCallFailure
            Log.w("Exact", "a sound has no level: ${known?.reason ?: e.javaClass.simpleName}")
            failure = known ?: ExactCallFailure("Unavailable", "The file of the sound cannot be read. Check its address and format")
        } finally {
            codec?.release()
            extractor.release()
        }
    }

    private fun decode(extractor: MediaExtractor, codec: MediaCodec) {
        val info = MediaCodec.BufferInfo()
        var fed = false
        while (!stopped) {
            val input = if (fed) -1 else codec.dequeueInputBuffer(WAIT_US)
            if (input >= 0) {
                val size = extractor.readSampleData(codec.getInputBuffer(input)!!, 0)
                fed = size < 0
                if (fed) codec.queueInputBuffer(input, 0, 0, 0, MediaCodec.BUFFER_FLAG_END_OF_STREAM)
                else codec.queueInputBuffer(input, 0, size, extractor.sampleTime, 0)
                extractor.advance()
            }
            val output = codec.dequeueOutputBuffer(info, WAIT_US)
            if (output < 0) continue
            val samples = codec.getOutputBuffer(output)!!
            samples.limit(info.offset + info.size).position(info.offset)
            add(samples.order(ByteOrder.nativeOrder()), info.presentationTimeUs, codec.outputFormat)
            codec.releaseOutputBuffer(output, false)
            if (info.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0) return
        }
    }

    private fun add(samples: ByteBuffer, start: Long, format: MediaFormat) {
        val channels = format.getInteger(MediaFormat.KEY_CHANNEL_COUNT)
        val rate = format.getInteger(MediaFormat.KEY_SAMPLE_RATE)
        // The platform decodes to 16-bit integers unless the format says otherwise.
        val floats = format.containsKey(MediaFormat.KEY_PCM_ENCODING) &&
            format.getInteger(MediaFormat.KEY_PCM_ENCODING) == AudioFormat.ENCODING_PCM_FLOAT
        var frame = 0L
        while (samples.remaining() >= channels * if (floats) 4 else 2) {
            var peak = 0f
            repeat(channels) { peak = maxOf(peak, abs(if (floats) samples.float else samples.short / 32768f)) }
            val at = ((start + frame++ * 1_000_000 / rate) / STEP_US).toInt()
            if (at !in count until peaks.size) continue
            if (at > count) count = at
            peaks[at] = maxOf(peaks[at], peak)
        }
    }

    private companion object {
        const val STEP_MS = 10
        const val STEP_US = 10_000L
        const val MAX_US = 600_000_000L
        const val WAIT_US = 10_000L
    }
}
