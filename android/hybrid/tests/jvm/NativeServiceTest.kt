package exact.android

import android.widget.FrameLayout

internal object NativeServiceTest {
    private fun requireEquals(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    fun viewsAndCallsShareOneService() {
        class Photos : AutoCloseable {
            val heard = ArrayList<String>()
            var closes = 0
            override fun close() { closes++ }
        }
        val activity = android.app.Activity()
        val canvas = ExactCanvasView(activity)
        fun open(calls: LocalCalls?) = createNativeViewHostSlot(
            activity, "dev.exact.test", FrameLayout(activity), SceneState(), canvas,
            onNativeEvent = { _, _, _, _, _ -> }, onHardResetSheets = {}, session = calls?.moduleContext,
        )
        val calls = LocalCalls(activity)
        val host = open(calls)
        val shown = host.shared.moduleContext.service(Photos::class.java, ::Photos)
        val call = ExactModuleContext(session = calls.moduleContext)
        call.service(Photos::class.java, ::Photos).heard.add("photo")
        requireEquals(listOf("photo"), shown.heard, "a view hears what an operation tells the service")
        host.onDestroyNativeViewHost()
        requireEquals(0, shown.closes, "the service outlives the views")
        calls.closeCalls()
        requireEquals(1, shown.closes, "the session closes the service once")

        val alone = open(null)
        val own = alone.shared.moduleContext.service(Photos::class.java, ::Photos)
        alone.onDestroyNativeViewHost()
        requireEquals(1, own.closes, "views without operations own their services")
    }
}
