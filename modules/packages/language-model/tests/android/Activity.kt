package android.app

import android.os.Bundle

class Activity : android.content.Context() {
    var focused = true
    val isFinishing = false
    val isDestroyed = false
    var observer: Application.ActivityLifecycleCallbacks? = null
    fun hasWindowFocus() = focused

    fun registerActivityLifecycleCallbacks(value: Application.ActivityLifecycleCallbacks) {
        check(observer == null)
        observer = value
    }

    fun unregisterActivityLifecycleCallbacks(value: Application.ActivityLifecycleCallbacks) {
        check(observer === value)
        observer = null
    }

    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected request")
    fun startActivityForResult(intent: android.content.Intent, code: Int): Unit = error("Unexpected launch")
    fun finishActivity(code: Int): Unit = error("Unexpected launch")
}
