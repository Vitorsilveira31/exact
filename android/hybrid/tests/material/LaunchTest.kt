package exact.local.reporter

import android.app.Activity
import android.app.Application
import android.os.Bundle
import exact.android.ExactActivity
import exact.android.ExactApplication
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

class ReportedApplication : ExactApplication() {
    val events = mutableListOf<String>()
}

/** A crash reporter starts here, before a page can fail. */
fun launch(app: Application) {
    val events = (app as? ReportedApplication)?.events ?: return
    events += "launch"
    app.registerActivityLifecycleCallbacks(object : Application.ActivityLifecycleCallbacks {
        override fun onActivityPreCreated(activity: Activity, state: Bundle?) {
            events += if (state == null) "page" else "page again"
        }
        override fun onActivityCreated(activity: Activity, state: Bundle?) {}
        override fun onActivityStarted(activity: Activity) {}
        override fun onActivityResumed(activity: Activity) {}
        override fun onActivityPaused(activity: Activity) {}
        override fun onActivityStopped(activity: Activity) {}
        override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) {}
        override fun onActivityDestroyed(activity: Activity) {}
    })
}

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29], application = ReportedApplication::class)
class LaunchTest {
    @Test fun aModuleStartsOnceBeforeTheFirstPage() {
        val events = (RuntimeEnvironment.getApplication() as ReportedApplication).events
        assertEquals(listOf("launch"), events)
        val page = Robolectric.buildActivity(ExactActivity::class.java)
        // This window has no native engine. Keep the owner from opening a plan or loading JNI.
        page.get().apply { setTheme(android.R.style.Theme_DeviceDefault_Light_NoActionBar) }.owner.close {}
        page.create()
        val state = Bundle().also { page.start().resume().pause().stop().saveInstanceState(it).destroy() }
        val next = Robolectric.buildActivity(ExactActivity::class.java)
        next.get().apply { setTheme(android.R.style.Theme_DeviceDefault_Light_NoActionBar) }.owner.close {}
        next.create(state)
        assertEquals(listOf("launch", "page", "page again"), events)
        next.destroy()
    }
}
