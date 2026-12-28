package android.text.format

object DateUtils {
    @JvmStatic fun formatElapsedTime(seconds: Long) = "%02d:%02d".format(seconds / 60, seconds % 60)
}
