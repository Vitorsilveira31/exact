package android.content

import android.app.AppOpsManager
import android.content.pm.PackageManager
import android.net.ConnectivityManager
import android.net.nsd.NsdManager
import android.net.wifi.WifiManager
import java.util.concurrent.Executor

class Configuration

class Resources { val configuration = Configuration() }

open class Context {
    val operations = AppOpsManager()
    val packageName = "dev.exact.speakers"
    val resources = Resources()
    val mainExecutor = Executor { it.run() }
    val applicationContext get() = this
    val nsd = NsdManager()
    val connectivity = ConnectivityManager()
    val wifi = WifiManager()
    /** Each new context asks the system through a client of its own. */
    val others = mutableListOf<Context>()

    fun createConfigurationContext(configuration: Configuration) = Context().also { others.add(it) }
    /** An app for Android 16 always hears that it holds the permission of the local network. */
    fun checkSelfPermission(name: String) = PackageManager.PERMISSION_GRANTED
    @Suppress("UNCHECKED_CAST")
    fun <T> getSystemService(type: Class<T>): T = listOf(nsd, connectivity, wifi, operations).single { type.isInstance(it) } as T
}
