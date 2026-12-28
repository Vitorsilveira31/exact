package android.os

class Bundle {
    val values = mutableMapOf<String, Any?>()
    fun putString(key: String, value: String?) = values.set(key, value)
    fun putStringArray(key: String, value: Array<String>) = values.set(key, value.toList())
    fun putInt(key: String, value: Int) = values.set(key, value)
}

object Build {
    object VERSION { var SDK_INT = 35 }
}
