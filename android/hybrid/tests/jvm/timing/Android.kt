package android.app

import android.view.Window

open class Activity {
    val window = Window()
    var isDestroyed = false

    open fun onStart() {}
    open fun onStop() {}
    open fun onDestroy() {
        isDestroyed = true
    }
    fun runOnUiThread(action: () -> Unit) = action()
}
