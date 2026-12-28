package exact.android

import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent

private const val TOUCH = 1 shl 4
private const val PEN = 2 shl 4
private const val CAPS = 1 shl 6
private const val NUM = 1 shl 7
private const val CAPS_LOCK = "CapsLock+"
private const val NUM_LOCK = "NumLock+"

/** What pressed, and the lock keys that are on, in the bits after the four modifiers. A mouse is 0. */
internal fun MotionEvent.pressFacts(index: Int): Int {
    var facts = when (getToolType(index)) {
        MotionEvent.TOOL_TYPE_MOUSE -> 0
        MotionEvent.TOOL_TYPE_STYLUS, MotionEvent.TOOL_TYPE_ERASER -> PEN
        // Android 10 can send a mouse source without a mouse tool.
        else -> if (isFromSource(InputDevice.SOURCE_MOUSE)) 0 else TOUCH
    }
    if (metaState and KeyEvent.META_CAPS_LOCK_ON != 0) facts = facts or CAPS
    if (metaState and KeyEvent.META_NUM_LOCK_ON != 0) facts = facts or NUM
    return facts
}

/** The lock keys that are on, before the modifiers of a chord. */
internal fun KeyEvent.locks() =
    (if (isCapsLockOn) CAPS_LOCK else "") + (if (isNumLockOn) NUM_LOCK else "")

internal fun String.withoutLocks() = removePrefix(CAPS_LOCK).removePrefix(NUM_LOCK)
