package android.hardware.display

class DisplayManager {
    interface DisplayListener {
        fun onDisplayAdded(id: Int)
        fun onDisplayRemoved(id: Int)
        fun onDisplayChanged(id: Int)
    }

    val listeners = mutableListOf<DisplayListener>()

    fun registerDisplayListener(listener: DisplayListener, handler: Any?) {
        listeners += listener
    }

    fun unregisterDisplayListener(listener: DisplayListener) {
        listeners -= listener
    }
}
