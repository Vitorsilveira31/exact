package exact.modules.exact_media

import android.annotation.SuppressLint
import android.app.Activity
import android.app.Application
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CameraMetadata
import android.hardware.camera2.CaptureRequest
import android.hardware.camera2.params.OutputConfiguration
import android.hardware.camera2.params.SessionConfiguration
import android.media.AudioManager
import android.media.AudioRecordingConfiguration
import android.media.MediaCodecList
import android.media.MediaFormat
import android.media.MediaRecorder
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.util.Range
import android.util.Size
import android.view.Surface
import exact.android.ExactModuleContext
import java.io.File
import java.util.concurrent.Executor
import kotlin.coroutines.Continuation
import kotlin.coroutines.suspendCoroutine
import kotlin.math.abs
import kotlin.math.max
import kotlin.math.min

/** What the app asks for. The camera gives the nearest that it offers. */
internal class MovieWish(val back: Boolean, val size: Size, val frameRate: Double, val maxDurationMs: Int)

/** The asked size as a camera lists it: longer side first, in the shape of 640 × 480 if a side is missing. */
internal fun pictureSize(width: Long?, height: Long?): Size {
    val across = width ?: height?.let { it * 4 / 3 } ?: 640
    val down = height ?: (across * 3 / 4)
    fun side(length: Long) = length.coerceIn(1, 1 shl 16).toInt()
    return Size(side(max(across, down)), side(min(across, down)))
}

/** The fitness distance of the web's constraints: https://www.w3.org/TR/mediacapture-streams/#dfn-fitness-distance */
private fun distance(offered: Int, asked: Double) = abs(offered - asked) / max(offered.toDouble(), asked)

/**
 * The rate and the size that are nearest to [wish] together, among those that [encodes] takes.
 * A range that starts low lets the camera slow down in the dark, so the highest start wins.
 */
internal fun nearest(
    ranges: List<Range<Int>>, sizes: List<Size>, wish: MovieWish, encodes: (Size, Int) -> Boolean,
): Pair<Range<Int>, Size>? = ranges.flatMap { range -> sizes.map { range to it } }
    .sortedWith(
        compareBy(
            { (range, size) ->
                distance(range.upper, max(wish.frameRate, 1.0)) +
                    distance(size.width, wish.size.width.toDouble()) + distance(size.height, wish.size.height.toDouble())
            },
            { (range, _) -> -range.lower },
        ),
    )
    .firstOrNull { (range, size) -> encodes(size, range.upper) }

/** How far a picture of the sensor is turned from upright while the display is turned by [display] degrees. */
internal fun turnOf(sensor: Int, display: Int, front: Boolean) =
    (if (front) sensor + display else sensor - display + 360) % 360

/** The view lends its camera and surface until the recorder calls the release function. */
internal typealias PreviewLease = Triple<CameraDevice, Surface, () -> Unit>

/** One movie, from [open] to [end]. All its work is on [thread]. */
internal class MovieTake(
    private val context: ExactModuleContext,
    private val activity: Activity,
    private val thread: Handler,
    private val wish: MovieWish,
    val file: File,
) : Application.ActivityLifecycleCallbacks {
    /** The camera can answer after the thread ended, and has to be closed also then. */
    private val answers = Executor { if (!thread.post(it)) it.run() }
    private var opening: Continuation<Unit>? = null
    private var camera: CameraDevice? = null
    private var preview: PreviewLease? = null
    private var sharedSession: CameraCaptureSession? = null
    private var recorder: MediaRecorder? = null
    private var recording = false
    private var ended = false

    /** Why the take ended without a file. */
    @Volatile var failure: Throwable? = null
        private set

    /** Returns when the recorder runs. */
    suspend fun open(lease: PreviewLease?) = suspendCoroutine { reply ->
        thread.post {
            if (ended) {
                lease?.third?.invoke()
                reply.resumeWith(Result.failure(IllegalStateException("Cancelled: stopped while opening the camera")))
            } else {
                preview = lease
                opening = reply
                attempt(::choose)
            }
        }
    }

    private fun attempt(block: () -> Unit) {
        try {
            block()
        } catch (error: Exception) {
            end(error)
        }
    }

    fun abandon() {
        if (!recording) end()
    }

    /** Keeps what was written. The first call decides. */
    fun end(error: Exception = IllegalStateException("Cancelled: the recording did not start")) {
        if (ended) return
        ended = true
        activity.unregisterActivityLifecycleCallbacks(this)
        // The camera must not send pictures to a recorder that stops.
        camera?.close()
        sharedSession?.close()
        // Without a picture `stop` throws, and the file is not a movie.
        failure = if (recording) runCatching { recorder?.stop() }.exceptionOrNull() else error
        recorder?.release()
        preview?.third?.invoke()
        preview = null
        if (failure != null) file.delete()
        opening?.resumeWith(Result.failure(error))
        opening = null
    }

    @SuppressLint("MissingPermission")
    private fun choose() {
        activity.registerActivityLifecycleCallbacks(this)
        check(!context.stopped) { "Unavailable: the app is in the background" }
        val manager = activity.getSystemService(CameraManager::class.java)
        preview?.let { (device, surface) ->
            val range = prepare(manager.getCameraCharacteristics(device.id))
            configure(device, range, surface)
            return
        }
        val lens = if (wish.back) CameraMetadata.LENS_FACING_BACK else CameraMetadata.LENS_FACING_FRONT
        // A camera that is not backward compatible, such as a depth sensor, need not give a recorder any picture.
        val (id, traits) = checkNotNull(
            manager.cameraIdList.map { it to manager.getCameraCharacteristics(it) }.minWithOrNull(
                compareBy(
                    { (_, traits) -> traits[CameraCharacteristics.LENS_FACING] != lens },
                    { (_, traits) ->
                        traits[CameraCharacteristics.REQUEST_AVAILABLE_CAPABILITIES]
                            ?.contains(CameraMetadata.REQUEST_AVAILABLE_CAPABILITIES_BACKWARD_COMPATIBLE) != true
                    },
                ),
            ),
        ) { "Unavailable: this device has no camera" }
        val range = prepare(traits)
        manager.openCamera(id, answers, object : CameraDevice.StateCallback() {
            override fun onOpened(device: CameraDevice) {
                if (ended) return device.close()
                camera = device
                attempt { configure(device, range) }
            }
            override fun onDisconnected(device: CameraDevice) = lose(device, "Unavailable: another app took the camera")
            override fun onError(device: CameraDevice, error: Int) = lose(device, "Unavailable: camera error $error")
        })
    }

    private fun lose(device: CameraDevice, why: String) {
        camera = device
        if (ended) device.close() else end(IllegalStateException(why))
    }

    /** Returns the range of rates for the camera. */
    private fun prepare(traits: CameraCharacteristics): Range<Int> {
        val sizes: Array<Size>? = traits[CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP]
            ?.getOutputSizes(MediaRecorder::class.java)
        check(!sizes.isNullOrEmpty()) { "Unavailable: the camera lists no size for a recording" }
        val ranges = traits[CameraCharacteristics.CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES].orEmpty()
        val encoders = MediaCodecList(MediaCodecList.REGULAR_CODECS)
        // A camera also lists sizes for photos and rates for small pictures, which no encoder takes together.
        val (range, size) = checkNotNull(nearest(ranges.toList(), sizes.toList(), wish) { size, rate ->
            val format = MediaFormat.createVideoFormat(MediaFormat.MIMETYPE_VIDEO_AVC, size.width, size.height)
            format.setInteger(MediaFormat.KEY_FRAME_RATE, rate)
            encoders.findEncoderForFormat(format) != null
        }) { "Unavailable: no encoder takes the camera's pictures" }
        val rate = range.upper
        val front = traits[CameraCharacteristics.LENS_FACING] == CameraMetadata.LENS_FACING_FRONT
        @Suppress("DEPRECATION")
        val display = activity.windowManager.defaultDisplay.rotation * 90
        @Suppress("DEPRECATION")
        val recorder = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) MediaRecorder(activity) else MediaRecorder()
        this.recorder = recorder
        recorder.setAudioSource(MediaRecorder.AudioSource.CAMCORDER)
        recorder.setVideoSource(MediaRecorder.VideoSource.SURFACE)
        recorder.setOutputFormat(MediaRecorder.OutputFormat.MPEG_4)
        recorder.setVideoEncoder(MediaRecorder.VideoEncoder.H264)
        recorder.setVideoSize(size.width, size.height)
        recorder.setVideoFrameRate(rate)
        // 0.15 bits for each pixel is 4 Mbit/s for 1280 × 720 at 30 frames a second.
        recorder.setVideoEncodingBitRate((size.width.toLong() * size.height * rate * 15 / 100).coerceAtMost(100_000_000).toInt())
        recorder.setAudioEncoder(MediaRecorder.AudioEncoder.AAC)
        recorder.setAudioSamplingRate(48_000)
        recorder.setAudioEncodingBitRate(128_000)
        recorder.setOrientationHint(turnOf(traits[CameraCharacteristics.SENSOR_ORIENTATION] ?: 0, display, front))
        recorder.setMaxDuration(wish.maxDurationMs)
        recorder.setOutputFile(file.path)
        recorder.setOnInfoListener { _, what, _ ->
            if (what == MediaRecorder.MEDIA_RECORDER_INFO_MAX_DURATION_REACHED ||
                what == MediaRecorder.MEDIA_RECORDER_INFO_MAX_FILESIZE_REACHED) end()
        }
        recorder.setOnErrorListener { _, what, _ ->
            // `stop` is not allowed after an error, so the file is not a movie.
            recording = false
            end(IllegalStateException("Unavailable: recorder error $what"))
        }
        recorder.registerAudioRecordingCallback(answers, Listener())
        recorder.prepare()
        return range
    }

    /**
     * Android gives silence to the app while a call has the microphone. A microphone that was off from the start
     * is the person's choice, and the pictures go on.
     */
    private inner class Listener : AudioManager.AudioRecordingCallback() {
        private var heard = false
        override fun onRecordingConfigChanged(configs: List<AudioRecordingConfiguration>) {
            if (configs.isEmpty()) return
            if (configs.none { it.isClientSilenced }) heard = true else if (heard) end()
        }
    }

    private fun configure(device: CameraDevice, range: Range<Int>, screen: Surface? = null) {
        val surface = checkNotNull(recorder).surface
        val request = device.createCaptureRequest(CameraDevice.TEMPLATE_RECORD).run {
            if (screen != null) addTarget(screen)
            addTarget(surface)
            set(CaptureRequest.CONTROL_AE_TARGET_FPS_RANGE, range)
            build()
        }
        val session = SessionConfiguration(
            SessionConfiguration.SESSION_REGULAR, listOfNotNull(screen, surface).map(::OutputConfiguration), answers,
            object : CameraCaptureSession.StateCallback() {
                override fun onConfigured(ready: CameraCaptureSession) {
                    if (ended) return ready.close()
                    if (screen != null) sharedSession = ready
                    attempt { record(ready, request) }
                }
                override fun onConfigureFailed(failed: CameraCaptureSession) =
                    end(IllegalStateException("Unavailable: the camera refused the recording"))
            },
        )
        // Some cameras choose their mode by the rate before the first picture.
        session.sessionParameters = request
        device.createCaptureSession(session)
    }

    private fun record(session: CameraCaptureSession, request: CaptureRequest) {
        session.setRepeatingRequest(request, null, thread)
        checkNotNull(recorder).start()
        recording = true
        opening?.resumeWith(Result.success(Unit))
        opening = null
    }

    override fun onActivityStopped(activity: Activity) {
        thread.post { end() }
    }
    override fun onActivityCreated(activity: Activity, state: Bundle?) = Unit
    override fun onActivityStarted(activity: Activity) = Unit
    override fun onActivityResumed(activity: Activity) = Unit
    override fun onActivityPaused(activity: Activity) = Unit
    override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) = Unit
    override fun onActivityDestroyed(activity: Activity) = Unit
}
