@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

import android.content.res.AssetManager

internal const val EVENT_STREAMS = false
internal typealias StreamSlot = Any

internal inline fun eventStreams(host: ExactActivity, crossinline address: (String) -> String): StreamSlot? = null

internal inline fun declareStreams(app: Long, assets: AssetManager) {}

internal inline fun StreamSlot.drain(handle: Long, nowMs: Long) {}
internal inline fun StreamSlot.wake() {}
internal inline fun StreamSlot.close() {}
