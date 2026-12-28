@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.graphics.Bitmap
import java.nio.ByteBuffer

internal const val IMAGE_BLUR = false
typealias ImageBlurHost = ImageFadeHost

internal fun SceneState.removeImageBlur(node: SceneNode) {}
internal fun SceneState.readImageBlur(node: SceneNode, buf: ByteBuffer) {}
internal fun SceneState.imageFit(node: SceneNode, density: Float) = node.objectFit
internal fun SceneState.shownImage(node: SceneNode, ready: Bitmap?) = ready
internal fun Bitmap.blurred(boxW: Int, boxH: Int, blurredFit: Int) = this
