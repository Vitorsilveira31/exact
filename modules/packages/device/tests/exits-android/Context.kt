package android.content

import android.app.ActivityManager
import android.content.pm.PackageManager

class Context(val activity: ActivityManager? = ActivityManager()) {
    val packageName = "dev.exact.exits"
    val packageManager = PackageManager()

    fun <T> getSystemService(type: Class<T>): T? = type.cast(activity)
}
