package android.content

import android.content.pm.PackageManager
import android.hardware.camera2.CameraManager
import java.nio.file.Files

open class Context {
    val cacheDir by lazy { Files.createTempDirectory("clip").toFile() }
    val applicationContext get() = this
    var mainExecutor = java.util.concurrent.Executor { it.run() }
    val granted = mutableSetOf<String>()

    fun checkSelfPermission(name: String) =
        if (name in granted) PackageManager.PERMISSION_GRANTED else PackageManager.PERMISSION_DENIED

    fun <T> getSystemService(type: Class<T>): T = type.cast(CameraManager)
}
