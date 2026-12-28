@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.MotionEvent
import android.view.accessibility.AccessibilityNodeInfo
import java.nio.ByteBuffer

internal const val INTEREST = false
typealias InterestCanvas = SurfaceCanvas
internal typealias InterestNode = DescribedNode

internal val SceneNode.hasHint get() = false
internal fun SceneNode.readInterest(buf: ByteBuffer) {}
internal fun SceneNode.forgetInterest() {}
internal fun SceneState.hint(node: SceneNode): String? = null
internal fun SceneState.spokenHint(node: SceneNode): CharSequence? = null
internal val InterestCanvas.hintAnchor: Any? get() = null
internal fun SceneState.describeHint(info: AccessibilityNodeInfo, node: SceneNode) {}
internal fun ExactCanvasView.hoverHint(event: MotionEvent) {}
internal fun ExactCanvasView.holdHint(hit: CanvasHitResult, event: MotionEvent) {}
internal fun ExactCanvasView.liftHint(event: MotionEvent) {}
internal fun ExactCanvasView.followHint() {}
internal fun ExactCanvasView.endHint() {}
