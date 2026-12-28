package android.app

import android.content.Context
import android.content.Intent

class KeyguardManager {
    var isDeviceSecure = true
}

class Activity : Context() {
    val isDestroyed = false
    val isFinishing = false
    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected permission")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")
}
