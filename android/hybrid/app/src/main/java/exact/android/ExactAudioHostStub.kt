@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

import android.content.Context
import java.nio.ByteBuffer

/** Compiled into APKs without an `audio`. The constant leaves no class or call behind. */
internal const val EXACT_AUDIO = false
internal typealias AudioHostSlot = Any

internal inline fun createAudioHost(context: Context, address: (String) -> String): AudioHostSlot? = null
internal inline fun AudioHostSlot.applyTail(buf: ByteBuffer) {}
internal inline fun AudioHostSlot.setOnScreen(value: Boolean) {}
internal inline fun AudioHostSlot.close() {}
