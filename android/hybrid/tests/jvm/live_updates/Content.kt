package android.content

import android.app.NotificationManager
import android.net.Uri
import android.os.Bundle

class PackageManager {
    fun getLaunchIntentForPackage(name: String): Intent? = Intent("main:$name")
}

class ApplicationInfo {
    fun loadLabel(packages: PackageManager): CharSequence = "Kitchen Post"
}

abstract class BroadcastReceiver {
    abstract fun onReceive(context: Context, intent: Intent)
}

class IntentFilter(val action: String)

open class Context {
    companion object { const val RECEIVER_NOT_EXPORTED = 4 }

    val sent = mutableListOf<Intent>()
    val receivers = mutableListOf<Pair<BroadcastReceiver, IntentFilter>>()
    fun registerReceiver(receiver: BroadcastReceiver, filter: IntentFilter): Intent? {
        receivers.add(receiver to filter)
        return null
    }
    fun registerReceiver(receiver: BroadcastReceiver, filter: IntentFilter, flags: Int): Intent? {
        check(flags == RECEIVER_NOT_EXPORTED)
        return registerReceiver(receiver, filter)
    }
    fun unregisterReceiver(receiver: BroadcastReceiver) = require(receivers.removeAll { it.first === receiver }) { "Receiver not registered" }
    fun sendBroadcast(intent: Intent) {
        check(intent.target == packageName) { "another app can read ${intent.action}" }
        sent.add(intent)
        for ((receiver, filter) in receivers.toList()) if (filter.action == intent.action) receiver.onReceive(this, intent)
    }
    /** An activity has no base context while its constructor and its field initializers run. */
    var attached = false
    val packageName: String get() = "dev.exact.delivery".also { check(attached) { "no base context yet" } }
    val packageManager = PackageManager()
    val applicationInfo = ApplicationInfo()
    var notifications = NotificationManager()
    fun <T> getSystemService(type: Class<T>): T {
        check(attached) { "no base context yet" }
        return type.cast(notifications)
    }
}

class Intent(var action: String) {
    companion object {
        const val ACTION_VIEW = "view"
        const val FLAG_ACTIVITY_SINGLE_TOP = 1
        const val FLAG_ACTIVITY_CLEAR_TOP = 2
    }

    var data: Uri? = null
    var identifier: String? = null
    var target: String? = null
    val extras = Bundle()
    fun setPackage(name: String) = apply { target = name }
    fun putExtra(name: String, value: String) = apply { extras.putString(name, value) }
    fun putExtras(more: Bundle) = apply { extras.values.putAll(more.values) }
    fun getStringExtra(name: String) = extras.getString(name)
    fun setAction(action: String) = apply { this.action = action }
    fun setData(data: Uri) = apply { this.data = data }
    fun addFlags(flags: Int) = this
    fun setIdentifier(identifier: String) = apply { this.identifier = identifier }
}
