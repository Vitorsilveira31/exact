package android.app

import android.content.ClipboardManager
import android.content.Context
import android.content.Intent

class Activity : Context() {
    val clipboard = ClipboardManager()
    var onService = {}
    val isDestroyed = false
    val isFinishing = false
    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected permission")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")

    @Suppress("UNCHECKED_CAST")
    override fun <T> getSystemService(type: Class<T>): T = (clipboard.takeIf(type::isInstance) as T).also { onService() }
}
