@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.content.Context

internal const val STATE_WORDS = false

internal val SceneNode.isTwoState: Boolean get() = false
internal fun SceneNode.stateWords(context: Context): CharSequence? = null
