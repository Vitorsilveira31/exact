// The preview session follows the Camera2 implementation in apps/frame.
package exact.local.camera

import android.graphics.Matrix
import android.graphics.SurfaceTexture
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.params.OutputConfiguration
import android.hardware.camera2.params.SessionConfiguration
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.util.Size
import android.view.Surface
import android.view.TextureView
import kotlin.math.max

/** A single preview session. The camera thread owns the device, session and output surface. */
internal class Capture(private val preview: TextureView, private val front: Boolean) : Lens, TextureView.SurfaceTextureListener {
    private val main = Handler(Looper.getMainLooper())
    private val manager = preview.context.getSystemService(CameraManager::class.java)
    private val thread = HandlerThread("camera.preview").apply { start() }
    private val worker = Handler(thread.looper)
    private val deviceClose = DeviceClose()
    private var camera: CameraDevice? = null
    private var session: CameraCaptureSession? = null
    private var surface: Surface? = null
    private lateinit var size: Size
    private var angle = 0
    private var active = true
    private var configured = false
    private var ready = false
    private var notify: ((Boolean) -> Unit)? = null
    private val timeout = Runnable { notify?.invoke(false) }

    override fun start(result: (Boolean) -> Unit) {
        notify = result
        main.postDelayed(timeout, 10_000)
        preview.surfaceTextureListener = this
        preview.surfaceTexture?.let { onSurfaceTextureAvailable(it, preview.width, preview.height) }
    }

    override fun onSurfaceTextureAvailable(texture: SurfaceTexture, width: Int, height: Int) {
        worker.post {
            attempt {
                val facing = if (front) CameraCharacteristics.LENS_FACING_FRONT
                    else CameraCharacteristics.LENS_FACING_BACK
                val id = manager.cameraIdList.first {
                    manager.getCameraCharacteristics(it)[CameraCharacteristics.LENS_FACING] == facing
                }
                val lens = manager.getCameraCharacteristics(id)
                angle = lens[CameraCharacteristics.SENSOR_ORIENTATION] ?: 0
                val sizes = checkNotNull(lens[CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP])
                    .getOutputSizes(SurfaceTexture::class.java)
                size = sizes.filter { it.width <= 1920 && it.height <= 1080 }
                    .maxByOrNull { it.width * it.height } ?: sizes.minBy { it.width * it.height }
                texture.setDefaultBufferSize(size.width, size.height)
                surface = Surface(texture)
                main.post {
                    if (notify != null) {
                        configured = true
                        align()
                    }
                }
                manager.openCamera(id, deviceEvents, worker)
                deviceClose.opening()
            }
        }
    }

    private fun attempt(action: () -> Unit) {
        if (!active) return
        try {
            action()
        } catch (_: Exception) {
            main.post { notify?.invoke(false) }
        }
    }

    private val deviceEvents = object : CameraDevice.StateCallback() {
        override fun onOpened(device: CameraDevice) {
            if (!active) return device.close()
            camera = device
            attempt {
                val output = OutputConfiguration(checkNotNull(surface))
                device.createCaptureSession(SessionConfiguration(
                    SessionConfiguration.SESSION_REGULAR, listOf(output), { worker.post(it) }, sessionEvents,
                ))
            }
        }

        override fun onDisconnected(device: CameraDevice) {
            device.close()
            deviceClose.ended()
            main.post { notify?.invoke(false) }
        }

        override fun onError(device: CameraDevice, error: Int) = onDisconnected(device)

        override fun onClosed(device: CameraDevice) {
            deviceClose.ended()
        }
    }

    private val sessionEvents = object : CameraCaptureSession.StateCallback() {
        override fun onConfigured(value: CameraCaptureSession) {
            if (!active) return value.close()
            session = value
            attempt {
                val request = checkNotNull(camera).createCaptureRequest(CameraDevice.TEMPLATE_PREVIEW)
                request.addTarget(checkNotNull(surface))
                value.setRepeatingRequest(request.build(), null, worker)
                // A reused TextureView can still hold the previous session's last frame.
                main.post { ready = notify != null }
            }
        }

        override fun onConfigureFailed(value: CameraCaptureSession) {
            main.post { notify?.invoke(false) }
        }
    }

    override fun onSurfaceTextureUpdated(texture: SurfaceTexture) {
        if (ready) {
            ready = false
            main.removeCallbacks(timeout)
            notify?.invoke(true)
        }
    }

    override fun onSurfaceTextureDestroyed(texture: SurfaceTexture): Boolean {
        notify?.invoke(false)
        return true
    }

    override fun onSurfaceTextureSizeChanged(texture: SurfaceTexture, width: Int, height: Int) {
        if (configured) align()
    }

    // Camera2 orients TextureView content for the natural display orientation.
    private fun align() {
        val w = preview.width.toFloat()
        val h = preview.height.toFloat()
        if (w <= 0f || h <= 0f) return
        val rotation = (preview.display?.rotation ?: return) * 90
        val naturalW = if (angle % 180 == 0) size.width else size.height
        val naturalH = if (angle % 180 == 0) size.height else size.width
        val factor = if (rotation % 180 == 0) max(w / naturalW, h / naturalH)
            else max(h / naturalW, w / naturalH)
        preview.setTransform(Matrix().apply {
            setScale(naturalW * factor / w, naturalH * factor / h, w / 2, h / 2)
            postRotate(-rotation.toFloat(), w / 2, h / 2)
        })
    }

    override fun close(completion: () -> Unit) {
        notify = null
        main.removeCallbacks(timeout)
        preview.surfaceTextureListener = null
        preview.visibility = TextureView.INVISIBLE
        worker.post {
            active = false
            session?.close()
            camera?.close()
            surface?.release()
            deviceClose.await {
                main.post(completion)
                thread.quitSafely()
            }
        }
    }
}
