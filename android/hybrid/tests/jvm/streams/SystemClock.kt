package android.os

/** A test adds the time that its device slept to [slept]. */
object SystemClock {
    @Volatile var slept = 0L

    @JvmStatic fun elapsedRealtime() = System.nanoTime() / 1_000_000 + slept
}
