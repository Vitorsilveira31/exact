package exact.android.orientation

import android.content.pm.ActivityInfo
import android.hardware.display.DisplayManager
import android.os.Build
import android.os.Bundle

internal const val ORIENTATION_LOCK = true

internal object OrientationNative {
    /**
     * Report the allowed, natural and shown directions, and return the directions that the
     * mounted requests leave. Zero means that no session is open.
     */
    @JvmStatic external fun observe(handle: Long, base: Int, natural: Int, observed: Int): Int
}

// Bits: portrait-primary, portrait-secondary, landscape-primary, landscape-secondary.
private const val ALL = 0b1111

// The directions by `Display.getRotation` of a display that is naturally portrait. A display that
// is naturally landscape starts one step later.
private val TURNS = intArrayOf(0b0001, 0b0100, 0b0010, 0b1000)

/** The platform's request for each set of directions, as `app.json` declares them. */
private val REQUESTS = mapOf(
    0b0001 to ActivityInfo.SCREEN_ORIENTATION_PORTRAIT,
    0b0010 to ActivityInfo.SCREEN_ORIENTATION_REVERSE_PORTRAIT,
    0b0100 to ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE,
    0b1000 to ActivityInfo.SCREEN_ORIENTATION_REVERSE_LANDSCAPE,
    0b0011 to ActivityInfo.SCREEN_ORIENTATION_SENSOR_PORTRAIT,
    0b1100 to ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE,
)

/** Narrow the window's directions while the scene requests it (LLP 1172.008.001 D3). */
open class OrientationActivity : ScreenActivity() {
    private data class Sample(val base: Int, val natural: Int, val observed: Int)

    // `requestedOrientation` still holds an earlier request after a relaunch.
    private var declared = ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED
    @Volatile private var sample = Sample(0, 0, 0)
    @Volatile private var mask = 0
    private lateinit var drain: () -> Unit

    // A half turn changes the display and sends no configuration change.
    private val displays = object : DisplayManager.DisplayListener {
        override fun onDisplayAdded(id: Int) {}
        override fun onDisplayRemoved(id: Int) {}
        override fun onDisplayChanged(id: Int) = resample()
    }

    internal fun bindOrientation(drain: () -> Unit) {
        this.drain = drain
    }

    /** Called on the engine owner after each scene read, so masks arrive in commit order. */
    internal fun exchangeOrientation(handle: Long) {
        val now = sample
        val next = OrientationNative.observe(handle, now.base, now.natural, now.observed)
        if (next == 0 || next == mask) return
        mask = next
        runOnUiThread { applyOrientation() }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        declared = packageManager.getActivityInfo(componentName, 0).screenOrientation
        sample = read()
    }

    override fun onStart() {
        super.onStart()
        getSystemService(DisplayManager::class.java).registerDisplayListener(displays, null)
        resample()
    }

    override fun onStop() {
        getSystemService(DisplayManager::class.java).unregisterDisplayListener(displays)
        super.onStop()
    }

    private fun resample() {
        val next = read()
        if (next == sample) return
        sample = next
        drain()
    }

    @Suppress("DEPRECATION")
    private fun read(): Sample {
        val screen = (if (Build.VERSION.SDK_INT >= 30) display else windowManager.defaultDisplay) ?: return sample
        val start = if (screen.mode.physicalWidth > screen.mode.physicalHeight) 1 else 0
        val natural = TURNS[start]
        val base = if (declared == ActivityInfo.SCREEN_ORIENTATION_NOSENSOR) {
            natural
        } else {
            REQUESTS.entries.firstOrNull { it.value == declared }?.key ?: ALL
        }
        // Until the display reaches an allowed direction, `current` has nothing to hold.
        return Sample(base, natural, TURNS[(start + screen.rotation) % 4] and base)
    }

    private fun applyOrientation() {
        val wanted = REQUESTS[mask] ?: declared
        if (requestedOrientation != wanted) requestedOrientation = wanted
    }
}
