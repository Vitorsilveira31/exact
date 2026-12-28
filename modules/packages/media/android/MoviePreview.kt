package exact.modules.exact_media.photo

import android.app.Activity
import android.graphics.SurfaceTexture
import android.hardware.camera2.CameraDevice
import android.os.Handler
import android.os.Looper
import android.view.Surface
import exact.android.ExactModuleContext
import exact.modules.exact_media.PreviewLease
import kotlin.coroutines.suspendCoroutine

internal suspend fun borrowCamera(context: ExactModuleContext, lost: () -> Unit): PreviewLease? =
    context.shutter().borrow(context, lost)

/** Only apps that record behind a preview need to hand the camera between sessions. */
internal class Shutter : CameraShutter() {
    private var retiring = false
    private var deferred: Pair<Lens, () -> Unit>? = null
    private var waitingForPicture: ((Boolean) -> Unit)? = null

    override fun preview(activity: Activity, facing: String, refuse: (Preview, String) -> Unit): LivePreview =
        Lens(activity, facing, refuse)

    suspend fun borrow(context: ExactModuleContext, lost: () -> Unit): PreviewLease? {
        val finder = active ?: return null
        if ((finder.live as? Lens)?.available != true) {
            val handler = Handler(Looper.getMainLooper())
            val visible = suspendCoroutine<Boolean> { reply ->
                val timeout = Runnable { waitingForPicture?.invoke(false) }
                waitingForPicture?.invoke(false)
                waitingForPicture = { ready ->
                    waitingForPicture = null
                    handler.removeCallbacks(timeout)
                    reply.resumeWith(Result.success(ready))
                }
                handler.postDelayed(timeout, 5000)
            }
            if (!visible) unavailable()
        }
        if (context.stopped || active !== finder) unavailable()
        return (finder.live as? Lens)?.borrow(lost) ?: unavailable()
    }

    private inner class Lens(activity: Activity, facing: String, refuse: (Preview, String) -> Unit) :
        LivePreview(activity, facing, refuse) {
        private var end: (() -> Unit)? = null
        private var retired: SurfaceTexture? = null
        override val available get() = super.available && end == null

        override fun onSurfaceTextureAvailable(texture: SurfaceTexture, width: Int, height: Int) {
            if (retiring) {
                deferred = this to { super.onSurfaceTextureAvailable(texture, width, height) }
            } else super.onSurfaceTextureAvailable(texture, width, height)
        }

        override fun onSurfaceTextureUpdated(texture: SurfaceTexture) {
            super.onSurfaceTextureUpdated(texture)
            if (available) waitingForPicture?.invoke(true)
        }

        fun borrow(lost: () -> Unit): PreviewLease {
            val camera = device ?: unavailable()
            val surface = target ?: unavailable()
            if (!available) unavailable()
            end = lost
            return Triple(camera, surface) {
                activity.mainExecutor.execute {
                    end = null
                    if (surface === target) {
                        try {
                            configure(camera, surface)
                        } catch (_: Exception) { fail("failed") }
                    } else {
                        camera.close()
                        surface.release()
                        retired?.release()
                        retired = null
                        retiring = false
                        val resume = deferred?.second
                        deferred = null
                        resume?.invoke()
                    }
                }
            }
        }

        override fun release(camera: CameraDevice?, surface: Surface) {
            val stop = end ?: return super.release(camera, surface)
            retiring = true
            stop()
        }

        override fun close() {
            if (deferred?.first === this) deferred = null
            super.close()
        }

        override fun onSurfaceTextureDestroyed(texture: SurfaceTexture): Boolean {
            close()
            if (end == null || retired != null) return true
            retired = texture
            return false
        }
    }
}
