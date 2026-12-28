package android.content.pm

class PackageManager {
    companion object {
        const val PERMISSION_GRANTED = 0
        const val FEATURE_FACE = "android.hardware.biometrics.face"
        const val FEATURE_FINGERPRINT = "android.hardware.fingerprint"
        const val FEATURE_IRIS = "android.hardware.biometrics.iris"
    }

    var sensors = setOf<String>()
    fun hasSystemFeature(name: String) = name in sensors
}
