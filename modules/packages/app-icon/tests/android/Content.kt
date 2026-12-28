package android.content

import android.content.pm.PackageManager

open class Context {
    val packageManager = PackageManager()
    val contentResolver = Any()
}

data class ComponentName(val name: String) {
    constructor(context: Context, name: String) : this(name)
}

class Intent(val action: String? = null) {
    companion object {
        const val FLAG_ACTIVITY_NEW_TASK = 0x10000000
    }

    constructor(other: Intent) : this(other.action) {
        extras.putAll(other.extras)
        flags = other.flags
        target = other.target
        only = other.only
    }

    val extras = mutableMapOf<String, String>()
    var flags = 0
    var target: String? = null
    var only: String? = null
    val data: Any? = null
    fun setPackage(name: String?) = apply { only = name }
    fun setClassName(context: Context, name: String) = apply { target = name }
    fun addFlags(more: Int) = apply { flags = flags or more }
}
