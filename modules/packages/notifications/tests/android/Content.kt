package android.content

import android.app.NotificationManager
import android.net.Uri

class PackageManager {
    fun getLaunchIntentForPackage(name: String): Intent? = Intent("main:$name")
}

class ApplicationInfo {
    fun loadLabel(packages: PackageManager): CharSequence = "Ring"
}

open class Context {
    val packageName = "dev.exact.ring"
    val packageManager = PackageManager()
    val applicationInfo = ApplicationInfo()
    val notifications = NotificationManager()
    @Suppress("UNCHECKED_CAST")
    fun <T> getSystemService(type: Class<T>): T = notifications.also { check(type.isInstance(it)) } as T
}

class Intent(var action: String) {
    companion object {
        const val ACTION_VIEW = "view"
        const val FLAG_ACTIVITY_SINGLE_TOP = 1
        const val FLAG_ACTIVITY_CLEAR_TOP = 2
    }

    var data: Uri? = null
    var flags = 0
    var identifier: String? = null
    fun setAction(action: String) = apply { this.action = action }
    fun setData(data: Uri) = apply { this.data = data }
    fun addFlags(flags: Int) = apply { this.flags = this.flags or flags }
    fun setIdentifier(identifier: String) = apply { this.identifier = identifier }
}
