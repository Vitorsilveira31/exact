package android.app

import android.hardware.display.DisplayManager
import android.view.Display

/** The part of an activity that chooses its directions. Each write is kept. */
open class Activity {
    class Launch(val screenOrientation: Int)
    class Packages(private val launch: Launch) {
        fun getActivityInfo(name: Any, flags: Int) = launch
    }
    class Windows(val defaultDisplay: Display)

    lateinit var screen: Display
    lateinit var packageManager: Packages
    val componentName: Any = "app"
    val displayManager = DisplayManager()
    val display get() = screen
    val windowManager get() = Windows(screen)
    val written = mutableListOf<Int>()
    var posts = 0
    var requestedOrientation = -1
        set(value) {
            field = value
            written += value
        }

    open fun onCreate(savedInstanceState: android.os.Bundle?) {}
    open fun onStart() {}
    open fun onStop() {}
    fun runOnUiThread(action: () -> Unit) {
        posts++
        action()
    }

    @Suppress("UNCHECKED_CAST")
    fun <T> getSystemService(type: Class<T>): T = displayManager as T
}
