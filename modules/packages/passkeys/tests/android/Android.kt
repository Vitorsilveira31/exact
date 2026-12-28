package android.app

import android.content.Context
import android.content.Intent
import java.util.concurrent.Executor

class Activity : Context() {
    val isDestroyed = false
    val isFinishing = false
    val mainExecutor = Executor { it.run() }
    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected dialog")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")
}

class KeyguardManager(var isDeviceSecure: Boolean = true)
