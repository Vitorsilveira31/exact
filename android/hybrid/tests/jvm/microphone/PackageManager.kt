package android.content.pm

class PackageManager(private val microphone: Boolean) {
    companion object {
        const val FEATURE_MICROPHONE = "android.hardware.microphone"
        const val PERMISSION_GRANTED = 0
    }
    fun hasSystemFeature(name: String) = microphone && name == FEATURE_MICROPHONE
}
