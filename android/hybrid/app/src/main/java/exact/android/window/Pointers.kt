package exact.android

import android.app.Activity
import android.app.Application
import android.hardware.input.InputManager
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.InputDevice

internal const val POINTERS = true

internal object PointersNative {
    /** Returns whether the owner must drain. */
    @JvmStatic external fun set(handle: Long, kinds: Int, nowMs: Long): Boolean
}

private const val FINGER = 1
private const val MOUSE = 2

private fun InputDevice.kinds(): Int {
    if (isVirtual || !isEnabled) return 0
    val finger = if (supportsSource(InputDevice.SOURCE_TOUCHSCREEN)) FINGER else 0
    // The touch screen of some phones also says that it is a mouse.
    val mouse = supportsSource(InputDevice.SOURCE_TOUCHPAD) ||
        isExternal && supportsSource(InputDevice.SOURCE_MOUSE)
    return finger or if (mouse) MOUSE else 0
}

/** Reports the pointers that the device has now, for `exactViewport()`. */
internal fun sendPointers(handle: Long, nowMs: Long): Boolean {
    var kinds = 0
    for (id in InputDevice.getDeviceIds()) kinds = kinds or (InputDevice.getDevice(id)?.kinds() ?: 0)
    return PointersNative.set(handle, kinds, nowMs)
}

internal fun Activity.watchPointers(owner: OwnerGate, handle: () -> Long, nowMs: () -> Long, drain: () -> Unit) {
    registerActivityLifecycleCallbacks(PointerWatch(getSystemService(InputManager::class.java)) {
        owner.execute {
            val h = handle()
            if (h != 0L && sendPointers(h, nowMs())) drain()
        }
    })
}

/** Reports a mouse that comes or goes while the activity is started, and what it missed before. */
internal class PointerWatch(private val input: InputManager, private val report: () -> Unit) :
    Application.ActivityLifecycleCallbacks, InputManager.InputDeviceListener {

    override fun onActivityStarted(activity: Activity) {
        input.registerInputDeviceListener(this, Handler(Looper.getMainLooper()))
        report()
    }

    override fun onActivityStopped(activity: Activity) = input.unregisterInputDeviceListener(this)

    override fun onInputDeviceAdded(id: Int) = report()
    override fun onInputDeviceRemoved(id: Int) = report()
    override fun onInputDeviceChanged(id: Int) = report()

    override fun onActivityDestroyed(activity: Activity) = activity.unregisterActivityLifecycleCallbacks(this)

    override fun onActivityCreated(activity: Activity, state: Bundle?) {}
    override fun onActivityResumed(activity: Activity) {}
    override fun onActivityPaused(activity: Activity) {}
    override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) {}
}
