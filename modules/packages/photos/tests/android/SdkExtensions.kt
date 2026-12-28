package android.os.ext

object SdkExtensions {
    var version = 1
    fun getExtensionVersion(sdk: Int): Int {
        check(sdk == 30)
        return version
    }
}
