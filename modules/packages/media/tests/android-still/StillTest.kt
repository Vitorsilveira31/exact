package exact.modules.exact_media.photo

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.SurfaceTexture
import android.hardware.camera2.CameraCharacteristics
import android.hardware.camera2.CameraManager
import android.hardware.camera2.CameraMetadata
import android.hardware.camera2.params.StreamConfigurationMap
import android.util.Size
import android.view.TextureView
import android.widget.FrameLayout
import android.widget.ImageView
import exact.android.ExactCallFailure
import exact.android.ExactModule
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import java.util.concurrent.Executor
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine
import org.json.JSONArray
import org.json.JSONObject

fun main() {
    val activity = Activity()
    val context = ExactModuleContext(androidContext = activity)
    val requests = mutableListOf<String>()
    activity.request = { requests.add(it) }
    val events = ExactNativeEvents({ _, _ -> }, { _, _, _ -> })
    val module = object : ExactModule(context) {}
    val finder = viewfinder(context).create(module, emptyMap(), events)
    val view = finder.view as FrameLayout
    val life = activity.watchers.single()
    fun reason(): String {
        val event = JSONObject.sent.single()
        JSONObject.sent.clear()
        check(event["exact:event"] == "unavailable")
        return (event["args"] as JSONArray).getString(0)
    }
    fun capture(): Result<String> {
        var answer: Result<String>? = null
        suspend { takePhoto(context) }.startCoroutine(Continuation(EmptyCoroutineContext) { answer = it })
        return checkNotNull(answer)
    }
    fun errorCode() = (capture().exceptionOrNull() as ExactCallFailure).code
    view.onVisibilityAggregated(true)
    life.onActivityResumed(activity)
    check(reason() == "denied")
    finder.setProps(mapOf("facingMode" to "user"))
    check(requests == listOf("android.permission.CAMERA"))
    check(reason() == "denied")
    finder.setProps(mapOf("facingMode" to "user"))
    check(JSONObject.sent.isEmpty() && errorCode() == "PermissionDenied")
    finder.setProps(mapOf("active" to "false"))
    activity.granted.add(requests.single())

    val texture = SurfaceTexture()
    fun start(preview: TextureView) {
        preview.surfaceTextureListener!!.onSurfaceTextureAvailable(texture, preview.width, preview.height)
    }
    fun open(facing: String): TextureView {
        finder.setProps(mapOf("facingMode" to facing))
        val preview = view.children.single() as TextureView
        start(preview)
        return preview
    }
    fun sensor(capability: Int, sizes: Array<Size>) = CameraCharacteristics(
        mapOf(
            CameraCharacteristics.LENS_FACING to CameraMetadata.LENS_FACING_BACK,
            CameraCharacteristics.REQUEST_AVAILABLE_CAPABILITIES to intArrayOf(capability),
            CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP to StreamConfigurationMap(sizes),
        ),
    )
    val lenses = CameraManager.cameras
    CameraManager.cameras = mapOf(
        "depth" to sensor(CameraMetadata.REQUEST_AVAILABLE_CAPABILITIES_DEPTH_OUTPUT, arrayOf(Size(640, 480))),
        "empty" to sensor(CameraMetadata.REQUEST_AVAILABLE_CAPABILITIES_BACKWARD_COMPATIBLE, emptyArray()),
    )
    open("environment")
    check(reason() == "missing" && errorCode() == "CameraUnavailable")
    check(view.children.isEmpty())
    CameraManager.cameras += lenses
    for ((lens, id) in listOf("environment" to "0", "user" to "1")) {
        val preview = open(lens)
        val camera = checkNotNull(CameraManager.last)
        check(camera.id == id && !camera.closed && camera.target != null)
        val listener = preview.surfaceTextureListener!!
        check(capture().isFailure)
        val normal = checkNotNull(preview.placement)
        check(normal.x == 1f && normal.y == 640f / 300)
        preview.width = 0
        listener.onSurfaceTextureSizeChanged(texture, 0, 300)
        check(preview.placement === normal)
        preview.width = 360
        preview.display!!.rotation = 1
        listener.onSurfaceTextureUpdated(texture)
        check(preview.placement?.angle == -90f)
        val photo = capture().getOrThrow()
        val posted = ArrayDeque<Runnable>()
        val executor = activity.mainExecutor
        activity.mainExecutor = Executor { posted.addLast(it) }
        if (lens == "user") {
            finder.setProps(mapOf("active" to "false"))
            finder.setProps(mapOf("active" to "false", "src" to photo))
        } else {
            finder.setProps(mapOf("src" to photo))
            finder.setProps(mapOf("src" to photo, "active" to "false"))
        }
        while (posted.isNotEmpty()) posted.removeFirst().run()
        activity.mainExecutor = executor
        val review = view.children.single() as ImageView
        check(review.scaleType == ImageView.ScaleType.CENTER_CROP && review.image == Bitmap(720, 1280, -90f))
        check(camera.closed && capture().isFailure)
        preview.display = null
        listener.onSurfaceTextureUpdated(texture)
        listener.onSurfaceTextureSizeChanged(texture, 360, 300)
        if (lens == "user") {
            finder.setProps(mapOf("src" to "expired"))
            check(reason() == "expired")
            check(view.children.isEmpty() && review.image == null)
        }
        finder.setProps(emptyMap())
        check(review.image == null)
        finder.setProps(mapOf("src" to photo))
        check(reason() == "expired")
    }
    for (lens in listOf("environment", "user")) {
        val preview = open(lens)
        preview.display!!.rotation = 1
        preview.surfaceTextureListener!!.onSurfaceTextureUpdated(texture)
        val answer = java.util.concurrent.CompletableFuture<String>()
        suspend { takeStillPhoto(context) }.startCoroutine(Continuation(EmptyCoroutineContext) {
            it.fold(answer::complete, answer::completeExceptionally)
        })
        val path = answer.get(10, java.util.concurrent.TimeUnit.SECONDS)
        check(path.startsWith("app:/tmp/"))
        val file = java.io.File(activity.cacheDir, path.removePrefix("app:/"))
        finder.setProps(mapOf("src" to path))
        val review = view.children.single() as ImageView
        val front = lens == "user"
        check(review.image == Bitmap(4000, 3000, if (front) 360f else 0f, front))
        check(file.exists() && CameraManager.last!!.closed)
        finder.setProps(emptyMap())
        check(!file.exists() && review.image == null)
    }
    val interrupted = open("environment")
    interrupted.surfaceTextureListener!!.onSurfaceTextureUpdated(texture)
    val closing = checkNotNull(CameraManager.last)
    closing.onConfigure = { finder.setProps(mapOf("active" to "false")) }
    val answers = mutableListOf<Result<String>>()
    suspend { takeStillPhoto(context) }.startCoroutine(Continuation(EmptyCoroutineContext) { answers.add(it) })
    check(answers.single().isFailure && closing.closed && android.os.Handler.timers.isEmpty())
    activity.cacheDir.deleteRecursively()

    val live = open("environment")
    live.surfaceTextureListener!!.onSurfaceTextureUpdated(texture)
    val unused = capture().getOrThrow()
    finder.setProps(mapOf("active" to "false", "src" to ""))
    finder.setProps(mapOf("src" to unused))
    check(reason() == "expired" && view.children.isEmpty())

    CameraManager.ready = false
    open("environment")
    val opening = checkNotNull(CameraManager.last)
    opening.callback.onError(opening, 1)
    check(reason() == "failed" && opening.closed) { "An error before onOpened left the camera open" }
    CameraManager.ready = true
    open("environment")
    val failed = checkNotNull(CameraManager.last)
    failed.callback.onError(failed, 1)
    check(reason() == "failed" && failed.closed && view.children.isEmpty())
    check(errorCode() == "CameraUnavailable")
    open("environment")
    check(CameraManager.last !== failed)
    life.onActivityStopped(activity)
    check(CameraManager.last!!.closed && view.children.isEmpty() && capture().isFailure)
    life.onActivityResumed(activity)
    check(view.children.single() is TextureView)
    val other = viewfinder(context).create(module, emptyMap(), events)
    val waiting = other.view as FrameLayout
    waiting.onVisibilityAggregated(true)
    check(reason() == "busy" && waiting.children.isEmpty())
    finder.destroy()
    val resumed = waiting.children.single() as TextureView
    start(resumed)
    resumed.surfaceTextureListener!!.onSurfaceTextureUpdated(texture)
    check(capture().isSuccess && JSONObject.sent.isEmpty())
    val atRisk = checkNotNull(CameraManager.last)
    val retry = viewfinder(context).create(module, emptyMap(), events)
    retry.view.onVisibilityAggregated(true)
    check(reason() == "busy")
    atRisk.callback.onDisconnected(atRisk)
    check(reason() == "failed" && atRisk.closed)
    check((retry.view as FrameLayout).children.single() is TextureView)
    other.destroy()
    retry.destroy()
    context.retire()
    val failures = listOf<suspend () -> String>({ takePhoto(context) }, { takeStillPhoto(context) }).map { call ->
        var failure: Throwable? = null
        call.startCoroutine(Continuation(EmptyCoroutineContext) { failure = it.exceptionOrNull() })
        failure
    }
    check(failures.all { (it as? ExactCallFailure)?.code == "CameraUnavailable" }) { failures }
    context.close()
    check(view.children.isEmpty() && activity.watchers.isEmpty())
}
