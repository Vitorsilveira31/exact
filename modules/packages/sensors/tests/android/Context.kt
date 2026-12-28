package android.content

import android.hardware.SensorManager

open class Context {
    val sensors = SensorManager()
    val applicationContext get() = this
    @Suppress("UNCHECKED_CAST")
    fun <T> getSystemService(type: Class<T>): T = sensors.also { check(type.isInstance(it)) } as T
}
