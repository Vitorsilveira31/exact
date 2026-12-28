package android.content

import android.app.PendingIntent
import android.appwidget.AppWidgetManager

open class Context {
    val home = AppWidgetManager()
    val packageName = "dev.exact.forecast"
    val pending = mutableListOf<PendingIntent>()
    val receivers = mutableListOf<Pair<String, BroadcastReceiver>>()
    fun registerReceiver(receiver: BroadcastReceiver, filter: IntentFilter): Intent? = null.also { receivers.add(filter.action to receiver) }
    fun registerReceiver(receiver: BroadcastReceiver, filter: IntentFilter, flags: Int): Intent? =
        registerReceiver(receiver, filter).also { check(flags == RECEIVER_NOT_EXPORTED) }
    fun unregisterReceiver(receiver: BroadcastReceiver) = check(receivers.removeAll { it.second === receiver })
    fun sendBroadcast(intent: Intent) {
        check(intent.target == packageName) { "Android refuses an unnamed receiver" }
        receivers.toList().forEach { (action, receiver) -> if (action == intent.action) receiver.onReceive(this, intent) }
    }
    companion object { const val RECEIVER_NOT_EXPORTED = 4 }

    fun <T> getSystemService(type: Class<T>): T? = type.cast(home)
}

data class ComponentName(val context: Context, val name: String)

class IntentFilter(val action: String)

abstract class BroadcastReceiver {
    abstract fun onReceive(context: Context, intent: Intent)
}

class Intent(val action: String) {
    var component: ComponentName? = null
    var target: String? = null
    private var identifier: String? = null
    val key get() = listOf(action, component, target, identifier)
    fun setPackage(name: String) = apply { target = name }
    fun setIdentifier(text: String) = apply { identifier = text }
    val extras = mutableMapOf<String, String>()
    fun setComponent(name: ComponentName) = apply { component = name }
    fun putExtra(name: String, value: String) = apply { extras[name] = value }
}
