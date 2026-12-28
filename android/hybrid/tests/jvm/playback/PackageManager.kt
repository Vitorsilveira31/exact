package android.content.pm

/** The features that a test takes away. */
class PackageManager {
    var lacks = emptySet<String>()
    fun hasSystemFeature(name: String) = name !in lacks

    companion object { const val FEATURE_PICTURE_IN_PICTURE = "android.software.picture_in_picture" }
}
