@file:Suppress("UNUSED_PARAMETER", "NOTHING_TO_INLINE")

package exact.android

import android.widget.FrameLayout

internal const val KEYBOARD_DISMISSAL = false

typealias KeyboardDismissalOwner = ScrollSnapHost
internal typealias KeyboardBackdrop = FrameLayout
internal inline val SceneState.keyboardDismissal get() = this

internal inline fun SceneState.dragBegan(view: ExactCanvasView, node: SceneNode, across: Boolean) {}
internal inline fun SceneState.dragMoved(node: SceneNode, y: Float, by: Float) = by
internal inline fun SceneState.dragEnded(velocity: Float) {}
