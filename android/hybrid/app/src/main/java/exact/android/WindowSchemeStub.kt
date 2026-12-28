@file:Suppress("UNUSED_PARAMETER")
package exact.android

internal const val VIEWPORT_SCHEME = false
typealias WindowScheme = QueuedScheme

/** The scheme in an app that does not read it. */
open class QueuedScheme {
    // The UI compares system samples. The displayed scene can still be one frame behind.
    private var observed = false

    internal fun startScheme(dark: Boolean) {
        observed = dark
    }

    internal inline fun sampleScheme(dark: Boolean, paletteChanged: Boolean, post: (Boolean) -> Unit) {
        if (observed == dark && !paletteChanged) return
        observed = dark
        post(dark)
    }

    /** The session has it, and no scene has brought it yet. Only the owner uses this. */
    private var queued: Boolean? = null

    internal fun requestScheme(dark: Boolean): Boolean {
        queued = dark
        return true
    }

    internal fun takeScheme(ready: Boolean): Boolean? {
        if (!ready) return null
        return queued.also { queued = null }
    }
}

internal fun ExactThemeState.setDark(handle: Long, dark: Boolean, nowMs: Long) = false
internal inline fun <T> ExactThemeState.drainScheme(accept: (Boolean) -> Boolean, take: () -> T): T = take()
