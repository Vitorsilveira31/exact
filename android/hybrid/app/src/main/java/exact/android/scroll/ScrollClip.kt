package exact.android

import java.nio.ByteBuffer

internal const val SCROLL_CLIP = true

/** How far past its edges a scroller draws its content, in dp. Touches keep the edges. */
open class ScrollClipNode : AccessSetNode() {
    internal var clipPastX = 0f
    internal var clipPastY = 0f
}

/** Read what follows the clip of a node. Bit 1 of its first byte announces it. */
internal fun SceneNode.readScrollClip(clip: Int, buf: ByteBuffer) {
    val past = clip and 2 != 0
    clipPastX = if (past) buf.float else 0f
    clipPastY = if (past) buf.float else 0f
}

internal fun SceneNode.resetScrollClip() {
    clipPastX = 0f
    clipPastY = 0f
}
