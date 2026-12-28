package android.content

import java.io.File
import java.io.InputStream

class ComponentName(val context: Context, val name: String) {
    val className get() = name
    constructor(context: Context, type: Class<*>) : this(context, type.name)
}

class Intent(val action: String? = null) {
    var target: ComponentName? = null
    var route: String? = null
    var flags = 0
    private val extras = HashMap<String, IntArray>()
    fun putExtra(name: String, vararg numbers: Int) = apply { extras[name] = numbers }
    private val texts = HashMap<String, String>()
    fun putExtra(name: String, text: String) = apply { texts[name] = text }
    fun getStringExtra(name: String) = texts[name]
    fun getIntExtra(name: String, other: Int) = extras[name]?.first() ?: other
    fun getIntArrayExtra(name: String) = extras[name]
    fun setComponent(component: ComponentName) = apply { target = component }
    fun setAction(action: String) = this
    fun setPackage(name: String) = this
    fun setData(data: android.net.Uri) = apply { route = data.text }
    var activity: String? = null
    fun addCategory(category: String) = apply { check(action == ACTION_MAIN && category == CATEGORY_LAUNCHER) }
    fun setClassName(context: Context, name: String) = apply { activity = name }
    fun addFlags(more: Int) = apply { flags = flags or more }

    companion object {
        const val ACTION_MAIN = "android.intent.action.MAIN"
        const val ACTION_VIEW = "android.intent.action.VIEW"
        const val CATEGORY_LAUNCHER = "android.intent.category.LAUNCHER"
        const val FLAG_ACTIVITY_NEW_TASK = 0x10000000
        const val FLAG_ACTIVITY_SINGLE_TOP = 0x20000000
        const val FLAG_ACTIVITY_CLEAR_TOP = 0x04000000
    }
}

class IntentFilter(val action: String)

abstract class BroadcastReceiver {
    abstract fun onReceive(context: Context, intent: Intent)
}

class Context(val filesDir: File) {
    val packageName = "test.trains"
    val applicationContext get() = this
    val packageManager = Packages()
    val applicationInfo = Application()
    val assets = Assets()
    val resources = Resources()
    val alarms = android.app.AlarmManager()
    val sent = ArrayList<String>()
    /** The home screen, which has no widget at first. */
    var home = android.appwidget.AppWidgetManager(android.os.Bundle(null))
    fun <T> getSystemService(type: Class<T>): T = type.cast(alarms)
    private val receivers = ArrayList<Pair<String, BroadcastReceiver>>()
    fun registerReceiver(receiver: BroadcastReceiver, filter: IntentFilter) { receivers.add(filter.action to receiver) }
    fun registerReceiver(receiver: BroadcastReceiver, filter: IntentFilter, flags: Int) = registerReceiver(receiver, filter)
    fun unregisterReceiver(receiver: BroadcastReceiver) = check(receivers.removeAll { it.second === receiver })
    fun sendBroadcast(intent: Intent) {
        intent.target?.let { sent.add(it.name) }
            ?: receivers.filter { it.first == intent.action }.forEach { it.second.onReceive(this, intent) }
    }

    companion object { const val RECEIVER_NOT_EXPORTED = 4 }
}

class PackageInfo(@JvmField val lastUpdateTime: Long)

class Packages {
    /** When the app was last updated. */
    var installed = 1L
    fun getPackageInfo(name: String, flags: Int) = PackageInfo(installed)
}

class Application {
    fun loadLabel(packages: Packages): CharSequence = "Trains"
}

class Assets {
    var broken = false
    fun open(name: String): InputStream {
        check(name == "widgets/61.plan") { name }
        if (broken) throw java.io.IOException("no plan")
        return ByteArray(1).inputStream()
    }
}

class Configuration { @JvmField var fontScale = 1f }

/** An id is the hash of its name, which [name] gives back. */
class Resources {
    val displayMetrics = android.util.DisplayMetrics()
    val configuration = Configuration()
    fun getIdentifier(name: String, type: String, of: String): Int {
        names[name.hashCode()] = name
        return name.hashCode()
    }

    companion object {
        private val names = HashMap<Int, String>()
        fun name(id: Int) = names[id] ?: "$id"
    }
}
