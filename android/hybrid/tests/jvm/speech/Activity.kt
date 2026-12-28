package android.app

class Activity : android.content.Context() {
    var observer: Application.ActivityLifecycleCallbacks? = null

    fun registerActivityLifecycleCallbacks(callback: Application.ActivityLifecycleCallbacks) {
        observer = callback
    }

    fun unregisterActivityLifecycleCallbacks(callback: Application.ActivityLifecycleCallbacks) {
        check(observer === callback)
        observer = null
    }
}
