package android.content

import android.content.pm.PackageManager
import android.content.res.Resources
import java.util.concurrent.Executor

open class Context {
    var granted = false
    val resources = Resources()
    /** The test's thread is the main thread. */
    val mainExecutor = Executor { it.run() }

    fun checkSelfPermission(name: String): Int {
        check(name == "android.permission.CAMERA")
        return if (granted) PackageManager.PERMISSION_GRANTED else PackageManager.PERMISSION_DENIED
    }
}
