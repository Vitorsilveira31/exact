package exact.android

import android.app.Activity
import capture.SurfaceCapture.HEIGHT
import capture.SurfaceCapture.WIDTH
import dev.exact.c23.C23Render
import org.junit.Test
import exact.local.diagnostics.processIdentity as diagnosticsIdentity
import java.io.File
import java.util.UUID
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

class IdentityRun : RustRender() {
    @Test override fun render() {
        super.render()
        C23Render().renderIdentity(::processIdentity)
    }

    internal override fun boot(activity: Activity, plan: ByteArray, planFile: File, measurer: TextMeasurer,
                               waker: AuthFenceWaker): Long {
        val ibc = planFile.resolveSibling("app.ibc").readBytes()
        check(ibc.isNotEmpty()) { "Missing Process Identity bytecode" }
        return IbexNative.createWithKeptAndIbc(
            plan, null, ibc, WIDTH.toFloat(), HEIGHT.toFloat(),
            windowFont(activity.resources.displayMetrics, null), 0f, 0f, 0f, 0f, false, measurer,
        )
    }

    // The diagnostic module owns the process UUID. Both tests can read it in
    // the same Robolectric sandbox without seeding randomness or editing a frame.
    private fun processIdentity(activity: Activity): String {
        val context = ExactModuleContext(androidContext = activity)
        try {
            val result = CompletableFuture<String>()
            val read: suspend () -> String = { diagnosticsIdentity(context) }
            read.startCoroutine(Continuation(EmptyCoroutineContext) { answer ->
                answer.fold(result::complete, result::completeExceptionally)
            })
            val id = result.get(25, TimeUnit.SECONDS)
            val uuid = UUID.fromString(id)
            check(uuid.version() == 4 && uuid.toString() == id)
            return id
        } finally {
            context.close()
        }
    }

    internal override fun exerciseModule(
        activity: Activity,
        handle: Long,
        press: (String) -> Unit,
        capture: (String, String) -> Unit,
    ) {
        ModuleRun(activity, handle).use { module ->
            capture("initial", "Read again")
            module.reply()
            val id = processIdentity(activity)
            capture("loaded", id)
            press("refresh")
            capture("refreshing", "Read again")
            module.reply()
            capture("refreshed", id)
        }
    }
}
