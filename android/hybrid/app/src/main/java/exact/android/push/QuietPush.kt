package exact.android

import android.os.Handler
import android.os.Looper
import android.view.View
import android.view.ViewGroup
import android.view.inspector.WindowInspector
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean

/** Only the Firebase service thread waits. A busy or closing window keeps the alert. */
object QuietPush {
    @JvmStatic private external fun matches(handle: Long, revision: Long, root: Int, path: String): Boolean

    fun shown(path: String): Boolean {
        val main = Looper.getMainLooper()
        if (Looper.myLooper() == main || path.length > 2048) return false
        val ui = Handler(main)
        val done = CountDownLatch(1)
        val quiet = AtomicBoolean()

        // Each step either hands completion to the next queue or releases the service.
        fun step(block: () -> Boolean) {
            var posted = false
            try {
                posted = block()
            } catch (_: LinkageError) {
                // The native host could not load.
            } finally {
                if (!posted) done.countDown()
            }
        }

        if (!ui.post {
            step {
                val canvas = focusedCanvas() ?: return@step false
                val activity = canvas.context as ExactActivity
                if (!activity.activityResumed || canvas.isDirty) return@step false
                val revision = activity.scene.revision
                val root = canvas.renderRootOverride
                val handle = activity.sessionHandle
                activity.owner.post {
                    step {
                        activity.sessionHandle == handle && matches(handle, revision, root, path) && ui.post {
                            try {
                                quiet.set(activity.sessionHandle == handle && activity.activityResumed &&
                                    activity.scene.revision == revision && canvas.renderRootOverride == root &&
                                    !canvas.isDirty && focusedCanvas() === canvas)
                            } finally {
                                done.countDown()
                            }
                        }
                    }
                }
            }
        }) return false
        return try {
            done.await(1, TimeUnit.SECONDS) && quiet.get()
        } catch (_: InterruptedException) {
            Thread.currentThread().interrupt()
            false
        }
    }

    private fun focusedCanvas(): ExactCanvasView? {
        val root = WindowInspector.getGlobalWindowViews().singleOrNull { it.hasWindowFocus() } ?: return null
        return canvasIn(root)
    }

    private fun canvasIn(view: View): ExactCanvasView? {
        if (!view.isShown || view.alpha == 0f) return null
        if (view is ExactCanvasView) {
            val activity = view.context as? ExactActivity ?: return null
            return view.takeIf { activity.javaClass == ExactActivity::class.java && it.isLaidOut }
        }
        if (view is ViewGroup) {
            for (i in 0 until view.childCount) canvasIn(view.getChildAt(i))?.let { return it }
        }
        return null
    }
}
