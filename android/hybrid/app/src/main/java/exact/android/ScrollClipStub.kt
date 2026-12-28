@file:Suppress("UNUSED_PARAMETER")

package exact.android

import java.nio.ByteBuffer

internal const val SCROLL_CLIP = false
typealias ScrollClipNode = AccessSetNode

internal inline val SceneNode.clipPastX get() = 0f
internal inline val SceneNode.clipPastY get() = 0f

internal fun SceneNode.readScrollClip(clip: Int, buf: ByteBuffer) {}
internal fun SceneNode.resetScrollClip() {}
