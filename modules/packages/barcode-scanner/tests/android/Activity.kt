package android.app

import android.content.Context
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

class Activity : Context() {
    var asked = 0
    val watchers = mutableListOf<Application.ActivityLifecycleCallbacks>()

    fun registerActivityLifecycleCallbacks(watcher: Application.ActivityLifecycleCallbacks) { watchers.add(watcher) }
    fun unregisterActivityLifecycleCallbacks(watcher: Application.ActivityLifecycleCallbacks) { watchers.remove(watcher) }
    fun requestPermissions(names: Array<String>, code: Int) {
        check(names.single() == "android.permission.CAMERA" && code >= 0)
        asked++
    }

    /** The system's question closes. */
    fun answer(granted: Boolean) {
        this.granted = granted
        watchers.toList().forEach { it.onActivityResumed(this) }
    }
}
