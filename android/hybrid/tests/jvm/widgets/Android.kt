package android.util

class DisplayMetrics { @JvmField var density = 2f; @JvmField var densityDpi = 320 }

data class SizeF(val width: Float, val height: Float)

object Log {
    @JvmStatic fun w(tag: String, text: String): Int { println("$tag: $text"); return 0 }
}
