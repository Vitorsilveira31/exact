package exact.modules.exact_barcode_scanner

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.ImageFormat
import android.graphics.SurfaceTexture
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CameraMetadata
import android.hardware.camera2.CaptureRequest
import android.hardware.camera2.params.OutputConfiguration
import android.hardware.camera2.params.SessionConfiguration
import android.media.Image
import android.media.ImageReader
import android.os.Handler
import android.os.SystemClock
import android.view.Surface
import java.util.concurrent.Executor
import kotlin.math.abs

/**
 * One run of a camera, from [open] to [close]. All its work is on [thread], which outlives
 * it, so that one run closes the camera before the next one opens it.
 */
internal class ScannerCamera(
    context: Context,
    private val thread: Handler,
    private val texture: SurfaceTexture,
    private val viewer: Viewer,
) {
    private val manager = context.getSystemService(CameraManager::class.java)
    /** The thread can end while the camera opens. The camera has to be closed also then. */
    private val answers = Executor { if (!thread.post(it)) it.run() }
    @Volatile private var closed = false
    private var device: CameraDevice? = null
    private var session: CameraCaptureSession? = null
    private var pictures: ImageReader? = null
    private var surface: Surface? = null
    private var focuses = false
    private var lights = false
    /** Clockwise, from a picture of the sensor to one that is upright in the natural orientation. */
    private var turn = 0
    private var front = false
    private var next = 0L
    private var reader = CodeReader(emptySet())
    private var torch = false

    /** How far the device is turned from its natural orientation, in degrees. */
    @Volatile var rotation = 0

    fun set(formats: Set<String>, torch: Boolean) = thread.post {
        if (formats != reader.formats) reader = CodeReader(formats)
        if (torch != this.torch) {
            this.torch = torch
            attempt { if (session != null) request() }
        }
    }

    fun open(facing: String) = thread.post {
        // An earlier run that was still opening closes its camera when the answer comes, which is in the queue by now.
        thread.post { choose(facing) }
    }

    private fun choose(facing: String) {
        attempt {
            val lens = if (facing == "user") CameraMetadata.LENS_FACING_FRONT else CameraMetadata.LENS_FACING_BACK
            // A device that lacks this camera uses the other one.
            val id = manager.cameraIdList.minByOrNull { manager.getCameraCharacteristics(it)[CameraCharacteristics.LENS_FACING] != lens }
            if (id == null) return@attempt fail("missing", "This device has no camera.")
            start(id)
        }
    }

    fun close() {
        // The camera can open while the thread ends, and then hears of this before `end` runs.
        closed = true
        thread.post(::end)
    }

    private fun end() {
        closed = true
        device?.close()
        pictures?.close()
        surface?.release()
    }

    /** The view opens the camera only with the permission, and a permission lost since then is an exception. */
    @SuppressLint("MissingPermission")
    private fun start(id: String) {
        if (closed) return
        val camera = manager.getCameraCharacteristics(id)
        val sizes = checkNotNull(camera[CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP])
        val shown = sizes.getOutputSizes(SurfaceTexture::class.java).toSet()
        // Enough for a small code, and the decoder keeps up with it. Every camera has a size in both lists.
        val size = sizes.getOutputSizes(ImageFormat.YUV_420_888).filter(shown::contains)
            .minBy { abs(it.width * it.height - 1280 * 720) }
        focuses = CameraMetadata.CONTROL_AF_MODE_CONTINUOUS_PICTURE in
            (camera[CameraCharacteristics.CONTROL_AF_AVAILABLE_MODES] ?: intArrayOf())
        lights = camera[CameraCharacteristics.FLASH_INFO_AVAILABLE] == true
        turn = camera[CameraCharacteristics.SENSOR_ORIENTATION] ?: 0
        front = camera[CameraCharacteristics.LENS_FACING] == CameraMetadata.LENS_FACING_FRONT
        viewer.opened(size, turn, front)
        texture.setDefaultBufferSize(size.width, size.height)
        surface = Surface(texture)
        pictures = ImageReader.newInstance(size.width, size.height, ImageFormat.YUV_420_888, 2).also {
            it.setOnImageAvailableListener({ images -> images.acquireLatestImage()?.use(::read) }, thread)
        }
        manager.openCamera(id, answers, object : CameraDevice.StateCallback() {
            override fun onOpened(camera: CameraDevice) {
                if (closed) return camera.close()
                device = camera
                attempt { configure(camera) }
            }
            override fun onDisconnected(camera: CameraDevice) = stopped(camera, "Another app took the camera.")
            override fun onError(camera: CameraDevice, error: Int) = stopped(
                camera,
                if (error == ERROR_CAMERA_IN_USE || error == ERROR_MAX_CAMERAS_IN_USE) "Another app uses the camera."
                else "The camera stopped with error $error.",
            )
        })
    }

    private fun configure(camera: CameraDevice) {
        val targets = listOf(OutputConfiguration(checkNotNull(surface)), OutputConfiguration(checkNotNull(pictures).surface))
        camera.createCaptureSession(SessionConfiguration(
            SessionConfiguration.SESSION_REGULAR, targets, answers,
            object : CameraCaptureSession.StateCallback() {
                override fun onConfigured(ready: CameraCaptureSession) {
                    if (closed) return
                    session = ready
                    attempt { request() }
                }
                override fun onConfigureFailed(failed: CameraCaptureSession) = stopped(camera, "The camera did not start.")
            },
        ))
    }

    private fun request() {
        val camera = device ?: return
        val request = camera.createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW)
        request.addTarget(checkNotNull(surface))
        request.addTarget(checkNotNull(pictures).surface)
        if (focuses) request[CaptureRequest.CONTROL_AF_MODE] = CameraMetadata.CONTROL_AF_MODE_CONTINUOUS_PICTURE
        if (lights && torch) request[CaptureRequest.FLASH_MODE] = CameraMetadata.FLASH_MODE_TORCH
        session?.setRepeatingRequest(request.build(), null, thread)
    }

    private fun read(picture: Image) {
        // A code needs no more than about twelve readings a second.
        val now = SystemClock.uptimeMillis()
        if (closed || now < next) return
        next = now + 80
        val rows = picture.planes[0]
        val bytes = rows.buffer
        // Seen from the front, the device turns the other way.
        val quarters = Math.floorMod(if (front) turn + rotation else turn - rotation, 360) / 90
        val upright = Luma.turned(picture.width, picture.height, rows.rowStride, quarters) { bytes[it] }
        viewer.read(reader.read(upright), upright.width, upright.height)
    }

    private fun stopped(camera: CameraDevice, message: String) {
        camera.close()
        if (!closed) fail("failed", message)
    }

    private fun fail(reason: String, message: String) {
        end()
        viewer.failed(reason, message)
    }

    /** The camera can be lost between any two calls. */
    private fun attempt(work: () -> Unit) {
        if (!closed) try { work() } catch (error: Exception) {
            fail("failed", error.message ?: "The camera did not start.")
        }
    }
}
