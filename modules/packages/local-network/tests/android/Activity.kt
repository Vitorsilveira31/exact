package android.app

import android.content.Context
import android.content.Intent
import android.os.Bundle

class Application {
    interface ActivityLifecycleCallbacks {
        fun onActivityCreated(activity: Activity, state: Bundle?)
        fun onActivityStarted(activity: Activity)
        fun onActivityResumed(activity: Activity)
        fun onActivityPaused(activity: Activity)
        fun onActivityStopped(activity: Activity)
        fun onActivitySaveInstanceState(activity: Activity, state: Bundle)
        fun onActivityDestroyed(activity: Activity)
    }
}

/** Knows what the person allows. */
class AppOpsManager {
    var allowed = true

    companion object {
        const val MODE_ALLOWED = 0
        const val MODE_IGNORED = 1
        fun permissionToOp(name: String): String? = "android:access_local_network".takeIf { name == "android.permission.ACCESS_LOCAL_NETWORK" }
    }

    fun unsafeCheckOpNoThrow(use: String, uid: Int, app: String): Int {
        check(use == "android:access_local_network" && uid == 10_001 && app == "dev.exact.speakers")
        return if (allowed) MODE_ALLOWED else MODE_IGNORED
    }
}

class Activity : Context() {
    val isDestroyed = false
    val isFinishing = false
    val watchers = mutableListOf<Application.ActivityLifecycleCallbacks>()

    fun registerActivityLifecycleCallbacks(watcher: Application.ActivityLifecycleCallbacks) { watchers.add(watcher) }
    fun unregisterActivityLifecycleCallbacks(watcher: Application.ActivityLifecycleCallbacks) { check(watchers.remove(watcher)) }
    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected request")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")
}
