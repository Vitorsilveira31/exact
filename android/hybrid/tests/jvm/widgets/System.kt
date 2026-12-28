package android.os

import android.util.SizeF

class Bundle(private val sizes: ArrayList<SizeF>?, private val numbers: Map<String, Int> = emptyMap()) {
    @Suppress("UNCHECKED_CAST")
    fun <T> getParcelableArrayList(key: String): ArrayList<T>? = sizes as ArrayList<T>?
    fun getInt(key: String, other: Int) = numbers[key] ?: other
}

object SystemClock {
    @JvmStatic fun elapsedRealtime() = 5_000L
}

object Build {
    object VERSION { @JvmField var SDK_INT = 31 }
    object VERSION_CODES { const val S = 31 }
}
