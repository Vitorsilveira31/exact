package android.view.accessibility

class AccessibilityManager {
    fun interface AccessibilityStateChangeListener {
        fun onAccessibilityStateChanged(enabled: Boolean)
    }
    val listeners = mutableListOf<AccessibilityStateChangeListener>()
    var isEnabled = false
        set(value) {
            field = value
            for (listener in listeners) listener.onAccessibilityStateChanged(value)
        }
    fun addAccessibilityStateChangeListener(next: AccessibilityStateChangeListener) {
        listeners += next
    }
    fun removeAccessibilityStateChangeListener(last: AccessibilityStateChangeListener) {
        check(listeners.remove(last))
    }
}

class AccessibilityEvent {
    var contentChangeTypes = 0
    companion object {
        const val TYPE_WINDOW_CONTENT_CHANGED = 2048
        const val CONTENT_CHANGE_TYPE_TEXT = 2
    }
}

class AccessibilityNodeInfo {
    var text: CharSequence? = null
    var contentDescription: CharSequence? = null
    var liveRegion = 0
}
