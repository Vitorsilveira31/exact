// The parts of Android that a car service meets.
package android.app

import android.content.Intent
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.os.IBinder

abstract class Service {
    val applicationInfo = ApplicationInfo()
    val packageManager = PackageManager
    val stopped = mutableListOf<Int>()

    open fun onCreate() {}
    abstract fun onBind(intent: Intent): IBinder
    open fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int = 1
    fun stopSelf(startId: Int) { stopped += startId }

    companion object {
        const val START_NOT_STICKY = 2
    }
}
