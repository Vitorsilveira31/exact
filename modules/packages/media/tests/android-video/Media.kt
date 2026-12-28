package android.media

import android.content.Context
import android.view.Surface
import java.io.File
import java.util.concurrent.Executor

class AudioRecordingConfiguration(val isClientSilenced: Boolean)

class AudioManager {
    abstract class AudioRecordingCallback {
        abstract fun onRecordingConfigChanged(configs: List<AudioRecordingConfiguration>)
    }
}

class MediaFormat(private val values: MutableMap<String, Any>) {
    companion object {
        const val MIMETYPE_VIDEO_AVC = "video/avc"
        const val KEY_MIME = "mime"
        const val KEY_DURATION = "durationUs"
        const val KEY_FRAME_RATE = "frame-rate"

        fun createVideoFormat(type: String, width: Int, height: Int) =
            MediaFormat(mutableMapOf(KEY_MIME to type, "width" to width, "height" to height))
    }

    fun setInteger(key: String, value: Int) { values[key] = value }
    fun getInteger(key: String) = values.getValue(key) as Int
    fun getString(key: String) = values[key] as String?
    fun getLong(key: String) = values.getValue(key) as Long
    fun getLong(key: String, otherwise: Long) = values[key] as Long? ?: otherwise
}

class MediaCodecList(kind: Int) {
    companion object {
        const val REGULAR_CODECS = 0
        /** The highest rate that the encoder takes at any size. */
        var fastest = 60
    }

    /** The encoder takes 1920 × 1080 at 30 frames a second and 1280 × 720 at 60. */
    fun findEncoderForFormat(format: MediaFormat) = "encoder".takeIf {
        format.getInteger(MediaFormat.KEY_FRAME_RATE) <= fastest && format.getInteger("width").toLong() * format.getInteger("height") * format.getInteger(MediaFormat.KEY_FRAME_RATE) <= 1920L * 1080 * 30
    }
}

class MediaRecorder(context: Context? = null) {
    object AudioSource { const val MIC = 1; const val CAMCORDER = 5 }
    object VideoSource { const val SURFACE = 2 }
    object OutputFormat { const val MPEG_4 = 2 }
    object AudioEncoder { const val AAC = 3 }
    object VideoEncoder { const val H264 = 2 }

    companion object {
        const val MEDIA_RECORDER_INFO_MAX_DURATION_REACHED = 800
        const val MEDIA_RECORDER_INFO_MAX_FILESIZE_REACHED = 801
        lateinit var last: MediaRecorder
        /** How many pictures the camera delivers before the end. */
        var pictures = 299
    }

    init { last = this }

    val surface = Surface()
    var size = 0 to 0
    var rate = 0
    var turn = -1
    var longest = 0
    var state = "new"
    private var path = ""
    private lateinit var info: (MediaRecorder, Int, Int) -> Unit
    private lateinit var failed: (MediaRecorder, Int, Int) -> Unit
    private lateinit var sound: AudioManager.AudioRecordingCallback

    fun setAudioSource(value: Int) {}
    fun setVideoSource(value: Int) {}
    fun setOutputFormat(value: Int) {}
    fun setVideoEncoder(value: Int) {}
    fun setVideoSize(width: Int, height: Int) { size = width to height }
    fun setVideoFrameRate(value: Int) { rate = value }
    fun setVideoEncodingBitRate(value: Int) {}
    fun setAudioEncoder(value: Int) {}
    fun setAudioSamplingRate(value: Int) {}
    fun setAudioEncodingBitRate(value: Int) {}
    fun setOrientationHint(value: Int) { turn = value }
    fun setMaxDuration(value: Int) { longest = value }
    fun setMaxFileSize(value: Long) {}
    fun setOutputFile(value: String) { path = value }
    fun setOnInfoListener(listener: (MediaRecorder, Int, Int) -> Unit) { info = listener }
    fun setOnErrorListener(listener: (MediaRecorder, Int, Int) -> Unit) { failed = listener }
    fun registerAudioRecordingCallback(executor: Executor, callback: AudioManager.AudioRecordingCallback) { sound = callback }

    fun prepare() { File(path).writeBytes(ByteArray(1)) }
    fun start() { state = "recording" }
    fun stop() {
        surface.events.add("recorder stopped")
        check(state == "recording")
        state = "stopped"
        if (pictures == 0) throw RuntimeException("stop failed")
        File(path).writeBytes(ByteArray(4096))
        MediaMetadataRetriever.files[path] = this
    }
    fun release() {
        check(state != "recording")
        state = "released"
        surface.events.add("recorder released")
    }

    fun inform(what: Int) = info(this, what, 0)
    fun fail() {
        state = "error"
        failed(this, 1, -1)
    }
    fun hear(silenced: Boolean) = sound.onRecordingConfigChanged(listOf(AudioRecordingConfiguration(silenced)))
}

/** 299 pictures last 4.983 seconds, and the sound 5.02 seconds. */
class MediaMetadataRetriever : AutoCloseable {
    companion object {
        const val METADATA_KEY_DURATION = 9
        const val METADATA_KEY_VIDEO_WIDTH = 18
        const val METADATA_KEY_VIDEO_HEIGHT = 19
        const val METADATA_KEY_VIDEO_ROTATION = 24
        const val METADATA_KEY_VIDEO_FRAME_COUNT = 32
        val files = mutableMapOf<String, MediaRecorder>()
    }

    private lateinit var movie: MediaRecorder
    fun setDataSource(path: String) { movie = files.getValue(path) }
    fun extractMetadata(key: Int): String? = when (key) {
        METADATA_KEY_DURATION -> 5020
        METADATA_KEY_VIDEO_WIDTH -> movie.size.first
        METADATA_KEY_VIDEO_HEIGHT -> movie.size.second
        METADATA_KEY_VIDEO_ROTATION -> movie.turn.takeIf { it != 0 }
        METADATA_KEY_VIDEO_FRAME_COUNT -> MediaRecorder.pictures
        else -> null
    }?.toString()
    override fun close() {}
}

/** The system leaves out the length of a track with one picture, because it is zero. */
class MediaExtractor {
    val trackCount = 2
    fun setDataSource(path: String) { check(path in MediaMetadataRetriever.files) }
    fun getTrackFormat(index: Int) = MediaFormat(
        if (index == 0) mutableMapOf("mime" to "audio/mp4a-latm", "durationUs" to 5_020_000L)
        else mutableMapOf<String, Any>("mime" to "video/avc").apply {
            if (MediaRecorder.pictures > 1) put("durationUs", 4_983_000L)
        },
    )
    fun release() {}
}
