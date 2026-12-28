package android.content.pm

class PackageInfo(@JvmField val versionName: String?, @JvmField val lastUpdateTime: Long)

class PackageManager {
    companion object { const val PERMISSION_GRANTED = 0 }

    var installed = PackageInfo("1.2.0", 1_000)
    fun getPackageInfo(name: String, flags: Int) = installed.also { check(name == "dev.exact.exits" && flags == 0) }
}
