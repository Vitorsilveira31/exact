package android.content

import android.content.pm.PackageManager
import android.media.AudioManager

/** A device with or without a microphone and a source for unprocessed sound. */
class Context(featured: Boolean = true, private val allowed: Boolean = true, private val plain: String? = null) {
    val applicationContext get() = this
    val packageManager = PackageManager(featured)
    fun checkSelfPermission(name: String): Int {
        check(name == "android.permission.RECORD_AUDIO")
        return if (allowed) PackageManager.PERMISSION_GRANTED else -1
    }
    fun <T> getSystemService(type: Class<T>): T? = type.cast(AudioManager(plain))
}
