package exact.android

import android.app.Application
import java.util.function.Consumer

/** Starts the modules with `app.launch` once for each process, before any activity (LLP 1172.008.003 D2). */
open class LaunchingApplication : Application() {
    override fun onCreate() {
        super.onCreate()
        val modules = Class.forName("exact.android.app.GeneratedLaunch").getDeclaredConstructor().newInstance()
        @Suppress("UNCHECKED_CAST")
        (modules as Consumer<Application>).accept(this)
    }
}
