package android.media

import java.util.concurrent.CountDownLatch
import java.util.concurrent.Semaphore
import java.util.concurrent.SynchronousQueue
import java.util.concurrent.TimeUnit.MILLISECONDS
import java.util.concurrent.TimeUnit.SECONDS

class AudioManager(private val plain: String?) {
    companion object {
        const val PROPERTY_SUPPORT_AUDIO_SOURCE_UNPROCESSED = "unprocessed"
    }
    fun getProperty(key: String) = plain.takeIf { key == PROPERTY_SUPPORT_AUDIO_SOURCE_UNPROCESSED }
}

class MediaRecorder {
    object AudioSource {
        const val VOICE_RECOGNITION = 6
        const val VOICE_COMMUNICATION = 7
        const val UNPROCESSED = 9
    }
}

class AudioFormat(val channelMask: Int, val encoding: Int) {
    companion object {
        const val CHANNEL_IN_MONO = 16
        const val ENCODING_PCM_FLOAT = 4
    }
    class Builder {
        private var mask = 0
        private var encoding = 0
        fun setSampleRate(rate: Int) = apply { check(rate == 48000) }
        fun setChannelMask(value: Int) = apply { mask = value }
        fun setEncoding(value: Int) = apply { encoding = value }
        fun build() = AudioFormat(mask, encoding)
    }
}

class AudioTimestamp {
    companion object {
        const val TIMEBASE_MONOTONIC = 0
    }
    @JvmField var framePosition = 0L
    @JvmField var nanoTime = 0L
}

class AudioRecordingConfiguration(val isClientSilenced: Boolean)

/** Hears what the test plays, one block for each read. The device records for one at a time. */
class AudioRecord(val source: Int) {
    companion object {
        const val SUCCESS = 0
        const val READ_BLOCKING = 0
        const val RECORDSTATE_RECORDING = 3
        const val ERROR_DEAD_OBJECT = -6
        /** Another app can hold the microphone. */
        @Volatile var busy = false
        private val held = Semaphore(1)
        val made = SynchronousQueue<AudioRecord>()
        val tried = Semaphore(0)
        fun next(): AudioRecord = checkNotNull(made.poll(20, SECONDS)) { "No recorder started" }
        fun getMinBufferSize(rate: Int, mask: Int, encoding: Int) =
            if (rate == 48000 && mask == AudioFormat.CHANNEL_IN_MONO) 3840 else -2
    }
    class Builder {
        private var source = 0
        fun setAudioSource(value: Int) = apply { source = value }
        fun setAudioFormat(format: AudioFormat) = apply { check(format.encoding == AudioFormat.ENCODING_PCM_FLOAT) }
        fun setBufferSizeInBytes(bytes: Int) = apply { check(bytes >= 3840) }
        fun build() = AudioRecord(source)
    }

    private val asked = Semaphore(0)
    private val blocks = SynchronousQueue<FloatArray>()
    private val gone = CountDownLatch(1)
    @Volatile var stamp: Pair<Long, Long>? = null
    @Volatile var activeRecordingConfiguration: AudioRecordingConfiguration? = AudioRecordingConfiguration(false)
    /** A broken device can go on after a stop. */
    @Volatile var stuck = false
    @Volatile private var stopped = false
    val reads get() = asked.availablePermits()
    var recordingState = 1
        private set

    fun startRecording() {
        if (busy || !held.tryAcquire()) return tried.release()
        recordingState = RECORDSTATE_RECORDING
        check(made.offer(this, 20, SECONDS))
    }
    /** Returns when the provider has kept the block and asks for the next, or has let go. */
    fun hear(block: FloatArray) {
        check(asked.tryAcquire(20, SECONDS))
        check(blocks.offer(block, 20, SECONDS))
        while (!asked.tryAcquire(1, MILLISECONDS)) if (gone.count == 0L) return
        asked.release()
    }
    fun read(data: FloatArray, offset: Int, size: Int, mode: Int): Int {
        check(offset == 0 && size == 480 && mode == READ_BLOCKING)
        asked.release()
        val deadline = System.nanoTime() + SECONDS.toNanos(20)
        var block = blocks.poll(1, MILLISECONDS)
        while (block == null) {
            if (stopped && !stuck) return 0
            check(System.nanoTime() < deadline) { "Nothing played" }
            block = blocks.poll(1, MILLISECONDS)
        }
        block.copyInto(data)
        return if (block.isEmpty()) ERROR_DEAD_OBJECT else block.size
    }
    fun getTimestamp(out: AudioTimestamp, base: Int): Int {
        check(base == AudioTimestamp.TIMEBASE_MONOTONIC)
        val (time, frame) = stamp ?: return -3
        out.nanoTime = time
        out.framePosition = frame
        return SUCCESS
    }
    fun stop() {
        check(gone.count == 1L) { "A released recorder cannot stop" }
        stopped = true
    }
    fun release() {
        if (recordingState == RECORDSTATE_RECORDING) held.release()
        gone.countDown()
    }
    fun awaitRelease() = check(gone.await(20, SECONDS)) { "The recorder stayed open" }
}
