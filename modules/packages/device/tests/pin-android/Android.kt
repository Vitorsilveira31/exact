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

    val callbacks = mutableListOf<ActivityLifecycleCallbacks>()
    fun registerActivityLifecycleCallbacks(callback: ActivityLifecycleCallbacks) { callbacks.add(callback) }
    fun unregisterActivityLifecycleCallbacks(callback: ActivityLifecycleCallbacks) { callbacks.remove(callback) }
}

class Activity : Context() {
    val application = Application()
    val isDestroyed = false
    val isFinishing = false
    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected permission")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")

    fun pause() = application.callbacks.toList().forEach { it.onActivityPaused(this) }
    fun resume() = application.callbacks.toList().forEach { it.onActivityResumed(this) }
}

class PendingIntent(private val context: Context, var intent: Intent) {
    fun send() = context.sendBroadcast(intent)

    companion object {
        const val FLAG_IMMUTABLE = 1 shl 26
        const val FLAG_MUTABLE = 1 shl 25
        const val FLAG_UPDATE_CURRENT = 1 shl 27

        @JvmStatic fun getBroadcast(context: Context, code: Int, intent: Intent, flags: Int): PendingIntent {
            check(intent.component == null || flags == FLAG_MUTABLE or FLAG_UPDATE_CURRENT) { "The launcher cannot add the number" }
            // Android compares everything but the extras, and then keeps one of both.
            return context.pending.find { it.intent.key == intent.key }?.also { it.intent = intent }
                ?: PendingIntent(context, intent).also(context.pending::add)
        }
    }
}
