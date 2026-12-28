package exact.android

import android.app.Activity
import capture.SurfaceCapture.HEIGHT
import capture.SurfaceCapture.WIDTH
import java.io.File

/** Boot the original checkout worker and sample its ready view before the first frame task. */
class ReporterRun : RustRender() {
    internal override fun boot(
        activity: Activity, plan: ByteArray, planFile: File, measurer: TextMeasurer, waker: AuthFenceWaker,
    ): Long {
        val ibc = planFile.resolveSibling("app.ibc").readBytes()
        check(ibc.isNotEmpty()) { "Missing checkout bytecode" }
        val window = WindowSample(
            WIDTH.toFloat(), HEIGHT.toFloat(), windowFont(activity.resources.displayMetrics, null),
            0f, 0f, 0f, 0f, 0f,
        )
        return createWithWallClock(
            plan, 0L, 0L, true, false, "", null, null, ibc, window, false, measurer, waker, activity,
        )
    }

    internal override fun exerciseModule(
        activity: Activity,
        handle: Long,
        press: (String) -> Unit,
        capture: (String, String) -> Unit,
    ) {
        ModuleRun(activity, handle).use { module ->
            module.reply()
            capture("initial", "Send test error")
        }
    }
}
