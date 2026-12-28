@file:Suppress("UNUSED_PARAMETER", "NOTHING_TO_INLINE", "UnusedReceiverParameter")
package exact.android

import android.view.KeyEvent
import android.view.MotionEvent

internal inline fun MotionEvent.pressFacts(index: Int) = 0
internal inline fun KeyEvent.locks() = ""
internal inline fun String.withoutLocks() = this
