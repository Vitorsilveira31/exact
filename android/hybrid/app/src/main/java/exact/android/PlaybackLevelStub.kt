@file:Suppress("NOTHING_TO_INLINE")

package exact.android

import android.content.Context

/** Nothing reads how loud a sound plays. */
internal const val PLAYBACK_LEVEL = false
typealias PlaybackLevelActivity = ShortcutActivity

internal inline fun Context.soundRuns() {}
