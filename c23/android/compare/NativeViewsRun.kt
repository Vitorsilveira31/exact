package exact.android

import android.Manifest.permission.CAMERA
import android.app.Activity
import android.content.pm.PackageManager.PERMISSION_DENIED
import android.graphics.Canvas
import android.os.SystemClock
import android.view.View
import android.widget.FrameLayout
import capture.SurfaceCapture.layout
import org.json.JSONObject
import org.robolectric.shadow.api.Shadow
import org.robolectric.shadows.ShadowActivity
import org.robolectric.shadows.ShadowLooper
import org.robolectric.shadows.ShadowPackageManager

/** Mount the original native modules with Android camera access denied. */
internal class NativeViewsRun(
    private val activity: Activity,
    private val scene: SceneState,
    private val canvas: ExactCanvasView,
    private val handle: Long,
) : AutoCloseable {
    private val permissions = Shadow.extract<ShadowPackageManager>(activity.packageManager)
    private val host = Shadow.extract<ShadowActivity>(activity)
    private var phase = ""

    init {
        check(activity.checkSelfPermission(CAMERA) == PERMISSION_DENIED)
        check(!activity.shouldShowRequestPermissionRationale(CAMERA))
    }

    // On the device ExactCanvasView clears a hole in its own hardware layer.
    // Keep that clear local to the layer when drawing the window into a bitmap.
    val surface: FrameLayout = object : FrameLayout(activity) {
        override fun drawChild(dst: Canvas, child: View, time: Long): Boolean {
            if (dst.isHardwareAccelerated || child.layerType != View.LAYER_TYPE_HARDWARE) {
                return super.drawChild(dst, child, time)
            }
            val save = dst.saveLayer(0f, 0f, width.toFloat(), height.toFloat(), null)
            try {
                return super.drawChild(dst, child, time)
            } finally {
                dst.restoreToCount(save)
            }
        }
    }.apply { addView(canvas) }

    private val calls = checkNotNull(localCallHost(activity))
    private val views = checkNotNull(createNativeViewHostSlot(
        activity, activity.packageName, surface, scene, canvas, ::event, {}, calls.moduleContext,
    ))

    init {
        calls.stopCalls(false)
        calls.resumeCalls()
        views.onResumeNativeViewHost()
    }

    private fun event(revision: Long, node: Int, generation: Int, kind: Int, value: String) {
        check(Native.nativeEvent(handle, revision, node, generation, kind, value, SystemClock.uptimeMillis())) {
            "Refused camera event $value: ${Native.lastError(handle)}"
        }
        val report = JSONObject(value)
        check(report.getString("exact:event") == "phase")
        phase = report.getJSONArray("args").getString(0)
    }

    fun apply(delta: ByteArray, flight: Long) {
        scene.applyDelta(delta)
        val whole = delta[12].toInt() == 1
        views.publishNativeViewScene(scene.revision, whole, canvas::syncGesturesFromScene, {})?.let { throw it }
        canvas.onSceneUpdated()
        val targets = views.captureCommandTargets()
        check(Native.acknowledgeDelta(handle, flight, scene.revision, scene.generation))
        calls.publishTargets(targets)
        views.sendWaitingSizes(handle, scene.revision)
        views.flushPendingNativeViewEvents()
        // Finder posts feed changes on the newly attached Android view.
        layout(surface)
        ShadowLooper.idleMainLooper()
    }

    private fun pressLabel(label: String) {
        val text = scene.nodes.values.single { it.text == label }
        val button = generateSequence(text) { scene.nodes[it.parentId] }.first { it.isPressable }
        check(Native.press(handle, scene.revision, button.id, button.generation, SystemClock.uptimeMillis()))
    }

    fun checkStock() {
        check(activity.getSharedPreferences("stock-v1", Activity.MODE_PRIVATE).all.isEmpty())
        check(activity.checkSelfPermission(CAMERA) == PERMISSION_DENIED)
        check(host.lastRequestedPermission == null)
        check(scene.nodes.values.single { it.testId == "code" }.text == "A.4")
        check(scene.nodes.values.single { it.testId == "notice" }.text == "Enter a product code or scan a label.")
    }

    fun exerciseFrame(press: (String) -> Unit, capture: (String, String) -> Unit) {
        capture("initial", "Enable camera")
        check(phase == "ask")
        pressLabel("Try sample")
        capture("sample", "SAMPLE")
        check(phase == "sample")
        press("grid")
        capture("grid", "Grid")
        // Android now reports an earlier denial when the user leaves sample mode.
        permissions.setShouldShowRequestPermissionRationale(CAMERA, true)
        pressLabel("Return to camera")
        capture("denied", "Allow camera access in Settings.")
        check(phase == "denied" && scene.nodes.values.any { it.text == "Open Settings" })
        check(activity.checkSelfPermission(CAMERA) == PERMISSION_DENIED)
        check(host.lastRequestedPermission == null)
    }

    override fun close() {
        permissions.setShouldShowRequestPermissionRationale(CAMERA, false)
        calls.pauseCalls()
        views.onPauseNativeViewHost()
        views.onDestroyNativeViewHost()
        calls.closeCalls()
    }
}
