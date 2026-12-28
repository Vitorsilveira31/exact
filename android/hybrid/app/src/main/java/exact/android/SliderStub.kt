@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import android.os.Bundle
import android.view.MotionEvent
import android.view.accessibility.AccessibilityNodeInfo
import java.nio.ByteBuffer

internal const val SLIDERS = false
internal typealias SliderOwner = ToggleOwner

internal val SceneState.keyed: SceneNode? get() = null
internal fun SceneState.sliderOf(node: SceneNode): Any? = null
internal fun SceneState.keySlider(canvas: ExactCanvasView, node: SceneNode?) {}
internal fun SceneState.readSlider(node: SceneNode, buf: ByteBuffer): FieldHints? = null
internal fun SceneState.forgetSlider(node: SceneNode) {}
internal fun Canvas.drawSlider(scene: SceneState, node: SceneNode, w: Float, h: Float, density: Float, paint: Paint) {}
internal fun SceneState.holdSlider(canvas: ExactCanvasView, hit: CanvasHitResult, event: MotionEvent) {}
internal fun SceneState.slide(canvas: ExactCanvasView, event: MotionEvent) = false
internal fun SceneState.sliderSettlement(canvas: ExactCanvasView, id: Int, wireKind: Int): (() -> Unit)? = null
internal fun SceneState.cancelSlide(canvas: ExactCanvasView) = false
internal fun SceneState.describeSlider(info: AccessibilityNodeInfo, node: SceneNode) {}
internal fun SceneState.adjustSlider(canvas: ExactCanvasView, node: SceneNode, action: Int, arguments: Bundle?) = false
internal fun SceneState.keepThumbs(canvas: ExactCanvasView) {}
