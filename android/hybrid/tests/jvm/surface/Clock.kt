package android.os

object SystemClock {
    @JvmStatic fun uptimeMillis() = 0L
}

class Build {
    object VERSION { const val SDK_INT = 33 }
}
