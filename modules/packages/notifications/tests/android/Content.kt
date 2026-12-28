package android.content

import android.app.AlarmManager
import android.app.NotificationManager
import android.net.Uri

class PackageManager

class ApplicationInfo {
    fun loadLabel(packages: PackageManager): CharSequence = "Ring"
}

/** The receivers of an app. Its contexts share them. */
class Broadcasts {
    class Registered(val receiver: BroadcastReceiver, val filter: IntentFilter, val permission: String?, val flags: Int)

    val registered = mutableListOf<Registered>()
}

abstract class BroadcastReceiver {
    abstract fun onReceive(context: Context, intent: Intent)
}

class IntentFilter(val action: String)

class Resources {
    /** The app's own drawables. */
    val drawables = mutableMapOf<String, Int>()
    fun getIdentifier(name: String, type: String, packageName: String): Int {
        check(drawables.isNotEmpty()) { "an app without an icon looks for one" }
        return drawables[name].takeIf { type == "drawable" && packageName == "dev.exact.ring" } ?: 0
    }
}

/** One preference file, which holds strings. */
class SharedPreferences {
    val all = mutableMapOf<String, Any?>()
    fun edit() = Editor()

    inner class Editor {
        private val next = all.toMutableMap()
        fun clear() = apply { next.clear() }
        fun putString(name: String, value: String) = apply { next[name] = value }
        fun apply() {
            all.clear()
            all.putAll(next)
        }
    }
}

open class Context {
    companion object {
        const val RECEIVER_NOT_EXPORTED = 4
        const val MODE_PRIVATE = 0
    }

    var broadcasts = Broadcasts()
    fun registerReceiver(receiver: BroadcastReceiver, filter: IntentFilter, permission: String?, handler: Any?, flags: Int): Intent? {
        broadcasts.registered.add(Broadcasts.Registered(receiver, filter, permission, flags))
        return null
    }
    fun unregisterReceiver(receiver: BroadcastReceiver) = check(broadcasts.registered.removeAll { it.receiver === receiver })
    fun sendBroadcast(intent: Intent) {
        check(intent.target == packageName) { "another app can read ${intent.action}" }
        for (row in broadcasts.registered.toList()) if (row.filter.action == intent.action) row.receiver.onReceive(this, intent)
    }
    val packageName = "dev.exact.ring"
    val applicationContext: Context get() = this
    val packageManager = PackageManager()
    val applicationInfo = ApplicationInfo()
    val notifications = NotificationManager()
    val alarms = AlarmManager()
    val resources = Resources()
    private val preferences = mutableMapOf<String, SharedPreferences>()
    fun getSharedPreferences(name: String, mode: Int) = preferences.getOrPut(name, ::SharedPreferences)
    fun <T> getSystemService(type: Class<T>): T = listOf(notifications, alarms).firstNotNullOf { if (type.isInstance(it)) type.cast(it) else null }
}

class Intent(var action: String) {
    companion object {
        const val ACTION_MAIN = "main"
        const val ACTION_VIEW = "view"
        const val CATEGORY_LAUNCHER = "launcher"
        const val FLAG_ACTIVITY_NEW_TASK = 4
        const val FLAG_ACTIVITY_SINGLE_TOP = 1
        const val FLAG_ACTIVITY_CLEAR_TOP = 2
    }

    constructor(context: Context, component: Class<*>) : this("") { this.component = component }

    var component: Class<*>? = null
    var data: Uri? = null
    var flags = 0
    var identifier: String? = null
    var activity: String? = null
    var target: String? = null
    private val extras = mutableMapOf<String, Array<String>>()
    fun addCategory(category: String) = apply { check(action == ACTION_MAIN && category == CATEGORY_LAUNCHER) }
    fun setClassName(context: Context, name: String) = apply { activity = name }
    fun setPackage(name: String) = apply { target = name }
    fun putExtra(name: String, value: Array<String>) = apply { extras[name] = value }
    fun getStringArrayExtra(name: String): Array<String>? = extras[name]
    fun setAction(action: String) = apply { this.action = action }
    fun setData(data: Uri) = apply { this.data = data }
    fun addFlags(flags: Int) = apply { this.flags = this.flags or flags }
    fun setIdentifier(identifier: String) = apply { this.identifier = identifier }
}
