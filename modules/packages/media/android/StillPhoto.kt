package exact.modules.exact_media.photo

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.ImageFormat
import android.graphics.Matrix
import android.hardware.camera2.CameraCaptureSession
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraDevice
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CaptureRequest
import android.hardware.camera2.params.OutputConfiguration
import android.hardware.camera2.params.SessionConfiguration
import android.media.ImageReader
import android.os.Handler
import android.os.Looper
import exact.android.ExactModuleContext
import java.io.File
import kotlin.coroutines.suspendCoroutine
import kotlin.concurrent.thread

suspend fun takeStillPhoto(context: ExactModuleContext): String = suspendCoroutine { reply ->
    val activity = context.androidContext as? Activity ?: unavailable()
    activity.mainExecutor.execute {
        runCatching {
            if (context.stopped) unavailable()
            val finder = context.shutter().active ?: unavailable()
            val preview = finder.camera() as? StillPreview ?: unavailable()
            preview.capture { result ->
                reply.resumeWith(result.mapCatching { picture ->
                    if (context.stopped || finder.live !== preview) {
                        picture.discard()
                        unavailable()
                    }
                    finder.keep(picture)
                })
            }
        }.onFailure { reply.resumeWith(Result.failure(it)) }
    }
}

/** Give each shutter request its own output so a late JPEG cannot answer a retry. */
internal open class StillPreview(activity: Activity, facing: String, refuse: (Preview, String) -> Unit) :
    Preview(activity, facing, refuse) {
    private var cancel: Runnable? = null

    override fun close() {
        super.close()
        cancel?.run()
    }

    fun capture(reply: (Result<Picture>) -> Unit) {
        val camera = device ?: unavailable()
        val surface = target ?: unavailable()
        if (!available || cancel != null) unavailable()
        val info = activity.getSystemService(CameraManager::class.java).getCameraCharacteristics(camera.id)
        val size = info[CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP]
            ?.getOutputSizes(ImageFormat.JPEG)
            ?.filter { it.width.toLong() * it.height <= 12_582_912 && maxOf(it.width, it.height) <= 4096 }
            ?.maxByOrNull { it.width * it.height } ?: unavailable()
        val front = facing == "user"
        val sensor = info[CameraCharacteristics.SENSOR_ORIENTATION] ?: unavailable()
        val rotation = (display?.rotation ?: unavailable()) * 90
        val angle = sensor + if (front) rotation else -rotation
        val handler = Handler(Looper.getMainLooper())
        val reader = ImageReader.newInstance(size.width, size.height, ImageFormat.JPEG, 1)
        lateinit var timeout: Runnable
        fun finish(result: Result<Picture>) {
            if (cancel !== timeout) {
                result.getOrNull()?.discard()
                return
            }
            cancel = null
            handler.removeCallbacks(timeout)
            reader.close()
            if (target === surface) {
                try {
                    configure(camera, surface)
                } catch (_: Exception) { fail("failed") }
            }
            reply(result)
        }
        timeout = Runnable { finish(runCatching { unavailable() }) }
        cancel = timeout
        streaming = false
        ready = false
        handler.postDelayed(timeout, 15000)
        try {
            reader.setOnImageAvailableListener({
                if (cancel !== timeout) return@setOnImageAvailableListener
                try {
                    val bytes = reader.acquireNextImage()?.use { image ->
                        val buffer = image.planes[0].buffer
                        ByteArray(buffer.remaining()).also { buffer.get(it) }
                    } ?: return@setOnImageAvailableListener
                    reader.setOnImageAvailableListener(null, null)
                    thread(name = "Still photo") {
                        val result = runCatching { save(bytes, angle, front) }
                        activity.mainExecutor.execute { finish(result) }
                    }
                } catch (_: Exception) { timeout.run() }
            }, handler)
            camera.createCaptureSession(SessionConfiguration(
                SessionConfiguration.SESSION_REGULAR, listOf(OutputConfiguration(reader.surface)), activity.mainExecutor,
                object : CameraCaptureSession.StateCallback() {
                    override fun onConfigureFailed(session: CameraCaptureSession) = timeout.run()
                    override fun onConfigured(session: CameraCaptureSession) {
                        if (cancel !== timeout) return session.close()
                        try {
                            val request = camera.createCaptureRequest(CameraDevice.TEMPLATE_STILL_CAPTURE)
                            request.addTarget(reader.surface)
                            request.set(CaptureRequest.JPEG_ORIENTATION, 0)
                            request.set(CaptureRequest.JPEG_QUALITY, 100.toByte())
                            session.capture(request.build(), null, handler)
                        } catch (_: Exception) { timeout.run() }
                    }
                },
            ))
        } catch (_: Exception) { timeout.run() }
    }

    private fun save(bytes: ByteArray, angle: Int, front: Boolean): Picture {
        val source = BitmapFactory.decodeByteArray(bytes, 0, bytes.size) ?: unavailable()
        val matrix = Matrix().apply {
            postRotate(angle.toFloat())
            if (front) postScale(-1f, 1f)
        }
        val oriented = Bitmap.createBitmap(source, 0, 0, source.width, source.height, matrix, false)
        if (source !== oriented) source.recycle()
        val folder = File(activity.cacheDir, "tmp").apply { mkdirs() }
        val file = File.createTempFile("still-", ".jpg", folder)
        try {
            file.outputStream().use { if (!oriented.compress(Bitmap.CompressFormat.JPEG, 100, it)) unavailable() }
            oriented.recycle()
            val review = BitmapFactory.decodeFile(file.path) ?: unavailable()
            return Picture("app:/tmp/${file.name}", review) { file.delete() }
        } catch (error: Throwable) {
            file.delete()
            throw error
        }
    }
}
