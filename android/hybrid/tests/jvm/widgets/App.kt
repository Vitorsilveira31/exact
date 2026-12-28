package android.app

import android.content.Context
import android.content.Intent

class PendingIntent(val intent: Intent) {
    companion object {
        const val FLAG_UPDATE_CURRENT = 0x08000000
        const val FLAG_IMMUTABLE = 0x04000000
        @JvmStatic fun getActivity(context: Context, code: Int, intent: Intent, flags: Int) = PendingIntent(intent)
        @JvmStatic fun getBroadcast(context: Context, code: Int, intent: Intent, flags: Int) = PendingIntent(intent)
    }
}

class AlarmManager {
    var at: Long? = null
    fun set(type: Int, time: Long, operation: PendingIntent) { at = time }
    fun cancel(operation: PendingIntent) { at = null }

    companion object {
        const val RTC = 1
    }
}
