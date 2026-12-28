package exact.local.camera

import android.Manifest.permission.CAMERA
import android.app.Activity
import android.app.Application
import android.content.pm.PackageManager
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.drawable.BitmapDrawable
import android.os.Bundle
import android.view.TextureView
import android.widget.FrameLayout
import android.widget.ImageView
import exact.android.ExactModule
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import exact.android.ExactNativeFactory
import exact.android.ExactNativeInstance

suspend fun requestCamera(context: ExactModuleContext): Boolean =
    context.androidContext?.checkSelfPermission(CAMERA) == PackageManager.PERMISSION_GRANTED ||
        context.requestPermission(CAMERA)

fun exactModule(context: ExactModuleContext): ExactModule = object : ExactModule(context) {
    override val views = mapOf(
        "camera-preview" to ExactNativeFactory { owner, props, events ->
            Finder(owner.androidContext as Activity, events).apply { setProps(props) }
        },
    )
}

private class Finder(private val activity: Activity, events: ExactNativeEvents) :
    ExactNativeInstance(events), Application.ActivityLifecycleCallbacks {
    private val preview = TextureView(activity)
    private val photo = ImageView(activity).apply { scaleType = ImageView.ScaleType.CENTER_CROP }
    private var paused = false
    private val feed = Preview(
        open = { front ->
            if (activity.checkSelfPermission(CAMERA) == PackageManager.PERMISSION_GRANTED) {
                preview.visibility = TextureView.VISIBLE
                Capture(preview, front)
            } else null
        },
        phase = { events.event("phase", it) },
        unavailable = { events.event("unavailable", "Camera unavailable") },
    )
    override val view = object : FrameLayout(activity) {
        override fun onVisibilityAggregated(visible: Boolean) {
            super.onVisibilityAggregated(visible)
            feed.show(visible && !paused)
        }
    }

    init {
        view.addView(preview, -1, -1)
        view.addView(photo, -1, -1)
        activity.registerActivityLifecycleCallbacks(this)
    }

    override fun setProps(props: Map<String, String>) {
        feed.select(props["front"]?.toBooleanStrict() ?: false)
    }

    override fun command(name: String, arguments: Map<String, Any?>) {
        when (name) {
            "shutter" -> feed.shutter {
                // The bitmap leaves out the transform of the view, so the drawable applies it.
                val pixels = preview.bitmap ?: return@shutter false
                val crop = preview.getTransform(Matrix())
                photo.setImageDrawable(object : BitmapDrawable(photo.resources, pixels) {
                    override fun draw(canvas: Canvas) = canvas.drawBitmap(bitmap, crop, paint)
                })
                true
            }
            "retake" -> feed.retake { photo.setImageDrawable(null) }
            else -> super.command(name, arguments)
        }
    }

    override fun onActivityPaused(activity: Activity) {
        if (activity !== this.activity) return
        paused = true
        photo.visibility = ImageView.INVISIBLE
        feed.show(false)
    }

    override fun onActivityResumed(activity: Activity) {
        if (activity !== this.activity) return
        paused = false
        photo.visibility = ImageView.VISIBLE
        feed.show(view.isShown)
    }

    override fun destroy() {
        activity.unregisterActivityLifecycleCallbacks(this)
        feed.destroy()
        photo.setImageDrawable(null)
    }

    override fun onActivityCreated(activity: Activity, state: Bundle?) {}
    override fun onActivityStarted(activity: Activity) {}
    override fun onActivityStopped(activity: Activity) {}
    override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) {}
    override fun onActivityDestroyed(activity: Activity) {}
}
