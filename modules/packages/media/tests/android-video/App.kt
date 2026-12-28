package android.app

import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.view.WindowManager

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
    val isDestroyed = false
    val isFinishing = false
    val windowManager = WindowManager()
    val watchers = mutableListOf<Application.ActivityLifecycleCallbacks>()

    fun registerActivityLifecycleCallbacks(watcher: Application.ActivityLifecycleCallbacks) { watchers.add(watcher) }
    fun unregisterActivityLifecycleCallbacks(watcher: Application.ActivityLifecycleCallbacks) { watchers.remove(watcher) }
    var request: (String) -> Unit = { error("The test answers for the host") }
    fun requestPermissions(names: Array<String>, code: Int) = request(names.single())
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")
}
