package exact.android

import android.app.Activity
import android.graphics.Color
import android.graphics.Insets
import android.os.Build
import android.view.View
import android.view.Window
import android.view.WindowInsets
import android.view.WindowInsetsController
import kotlin.math.abs
import kotlin.math.roundToInt

internal fun keyboardHeight(imeBottom: Int, navigationBottom: Int, height: Float, top: Float, density: Float): Float {
    val available = ((height - top) * density).roundToInt()
    return if (imeBottom > navigationBottom && imeBottom < available) imeBottom / density else 0f
}

/** UI-thread window measurements. Only immutable samples cross to the session owner. */
internal open class ExactWindowInsets(
    private val activity: Activity,
    val density: Float,
    private val onResize: (WindowSample) -> Unit,
) : TurnInsets() {
    private var top = 0f
    private var right = 0f
    private var bottom = 0f
    private var left = 0f
    private var imeBottom = 0
    private var navigationBottom = 0
    private val safeTypes: Int
        get() = WindowInsets.Type.systemBars() or WindowInsets.Type.displayCutout()

    var current: WindowSample = initialSample()
        private set
    var padded: WindowSample? = null
        private set

    private fun initialSample(): WindowSample {
        if (Build.VERSION.SDK_INT >= 30) {
            val metrics = activity.windowManager.currentWindowMetrics
            val bounds = metrics.bounds
            readSafeArea(metrics.windowInsets.getInsetsIgnoringVisibility(safeTypes))
            if (DISPLAY_CORNER) readCorner(metrics.windowInsets, density)
            return sample(bounds.width() / density, bounds.height() / density)
        }
        val dm = activity.resources.displayMetrics
        return sample(dm.widthPixels / density, dm.heightPixels / density)
    }

    private fun readSafeArea(safe: Insets) {
        top = safe.top / density
        right = safe.right / density
        bottom = safe.bottom / density
        left = safe.left / density
    }

    @Suppress("DEPRECATION")
    private fun readLegacyInsets(view: View, insets: WindowInsets) {
        // API 29 combines the bars and the keyboard. Treat the excess over the stable inset as the keyboard.
        // Only the window root still has that inset. Take off what the views above, such as a tab bar, consumed.
        val root = view.rootWindowInsets ?: insets
        val reach = insets.systemWindowInsetBottom
        val taken = maxOf(0, root.systemWindowInsetBottom - reach)
        navigationBottom = maxOf(0, root.stableInsetBottom - taken)
        imeBottom = if (reach > navigationBottom) reach else 0
        // Include any larger cutout on each edge.
        val cutout = insets.displayCutout
        top = maxOf(insets.systemWindowInsetTop, cutout?.safeInsetTop ?: 0) / density
        right = maxOf(insets.systemWindowInsetRight, cutout?.safeInsetRight ?: 0) / density
        bottom = maxOf(minOf(reach, navigationBottom), cutout?.safeInsetBottom ?: 0) / density
        left = maxOf(insets.systemWindowInsetLeft, cutout?.safeInsetLeft ?: 0) / density
    }

    fun attach(root: View) {
        root.setOnApplyWindowInsetsListener { view, insets ->
            readInsets(view, insets)
            insets
        }
        root.addOnLayoutChangeListener { view, _, _, _, _, _, _, _, _ -> updateSize(view) }
        if (SCREEN_TURN) watchTurn(activity)
    }

    protected open fun readInsets(view: View, insets: WindowInsets) {
        if (Build.VERSION.SDK_INT >= 30) {
            readSafeArea(insets.getInsets(safeTypes))
            val ime = WindowInsets.Type.ime()
            imeBottom = if (insets.isVisible(ime)) insets.getInsets(ime).bottom else 0
            navigationBottom = insets.getInsets(WindowInsets.Type.navigationBars()).bottom
        } else {
            readLegacyInsets(view, insets)
        }
        // A report of the new size takes the new radius along.
        val before = current
        val corner = DISPLAY_CORNER && readCorner(view, insets, density)
        updateSize(view)
        if (corner && current === before) onResize(current)
    }

    protected open fun updateSize(view: View) {
        if (view.width > 0 && view.height > 0) resample(view.width / density, view.height / density)
    }

    open fun resample(width: Float = current.width, height: Float = current.height) {
        val next = sample(width, height, current)
        if (next == current) return
        current = next
        onResize(next)
    }

    private fun sample(width: Float, height: Float, previous: WindowSample? = null): WindowSample {
        val font = windowFont(activity.resources.displayMetrics, previous)
        val keyboard = keyboardHeight(imeBottom, navigationBottom, height, top, density)
        val turn = if (SCREEN_TURN) readTurn(activity, width, height, previous) else 0
        return WindowSample(width, height, font, top, right, bottom, left, keyboard, turn)
    }

    fun pad(root: View, sample: WindowSample, background: Int) {
        val d = activity.resources.displayMetrics.density
        padded = sample
        root.setBackgroundColor(background)
        root.setPadding(
            (sample.left * d).roundToInt(),
            (sample.top * d).roundToInt(),
            (sample.right * d).roundToInt(),
            (sample.bottom * d).roundToInt(),
        )
    }

    fun unpad(root: View) {
        padded = null
        root.background = null
        root.setPadding(0, 0, 0, 0)
    }
}

@Suppress("DEPRECATION")
internal fun Window.applyEdgeToEdge(background: Int) {
    if (Build.VERSION.SDK_INT >= 30) {
        setDecorFitsSystemWindows(false)
    } else {
        decorView.systemUiVisibility = decorView.systemUiVisibility or
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
    }
    if (Build.VERSION.SDK_INT < 35) statusBarColor = Color.TRANSPARENT
    // From Android 15, a window without this colour keeps dark buttons while its theme is light.
    navigationBarColor = Color.TRANSPARENT
    decorView.setBackgroundColor(background)
    // Installing the decor reads the theme's contrast setting.
    if (Build.VERSION.SDK_INT >= 29) isNavigationBarContrastEnforced = false
}

internal fun View.reportVelocity(pxPerSec: Float) {
    if (Build.VERSION.SDK_INT >= 35) {
        try {
            frameContentVelocity = abs(pxPerSec)
        } catch (_: Throwable) {
        }
    }
}

/** The fastest rate the display has at its current resolution. */
@Suppress("DEPRECATION")
internal fun Window.fastestRefreshRate(): Float {
    val display = windowManager.defaultDisplay
    val size = display.mode
    var fastest = 0f
    for (mode in display.supportedModes) {
        if (mode.physicalWidth == size.physicalWidth && mode.physicalHeight == size.physicalHeight &&
            mode.refreshRate > fastest
        ) fastest = mode.refreshRate
    }
    return fastest
}

/** Some phones keep a window at 60 Hz unless it asks for a faster rate. */
@Suppress("DEPRECATION")
internal fun Window.preferFastestRefresh(active: Boolean, displayChanged: Boolean = false) {
    val params = attributes
    if (!displayChanged && active == (params.preferredRefreshRate != 0f)) return
    val fastest = if (active) fastestRefreshRate() else 0f
    if (params.preferredRefreshRate != fastest) {
        params.preferredRefreshRate = fastest
        attributes = params
    }
}

private const val LIGHT_BARS = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or
    WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS

// Android 11 forgets the requested appearance when it copies new window attributes, and then
// follows the theme. Request it again even when the flags match, as they do for light icons.
internal inline fun Window.keepBarIcons(update: () -> Unit) {
    if (Build.VERSION.SDK_INT != 30) return update()
    val bars = peekDecorView()?.windowInsetsController ?: return update()
    val icons = bars.systemBarsAppearance
    update()
    bars.setSystemBarsAppearance(icons, LIGHT_BARS)
}

@Suppress("DEPRECATION")
internal fun Window.applySystemBarAppearance(dark: Boolean) {
    // Seed both bars at launch. Once attached, the canvas owns the status icons.
    val navigationOnly = STATUS_BAR_STYLE && decorView.isAttachedToWindow
    if (Build.VERSION.SDK_INT >= 30) {
        val mask = if (navigationOnly) WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS else LIGHT_BARS
        insetsController?.setSystemBarsAppearance(if (dark) 0 else mask, mask)
    } else {
        val navigation = View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR
        decorView.showDarkIcons(!dark, if (navigationOnly) navigation else navigation or View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR)
    }
}

/** API 29 asks for dark bar icons through the view's flags. */
@Suppress("DEPRECATION")
internal fun View.showDarkIcons(dark: Boolean, bars: Int) {
    systemUiVisibility = if (dark) systemUiVisibility or bars else systemUiVisibility and bars.inv()
}
