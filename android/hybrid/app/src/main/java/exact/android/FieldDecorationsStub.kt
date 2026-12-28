@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")

package exact.android

import java.nio.ByteBuffer

internal const val FIELD_DECORATIONS = false
typealias DecoratedNode = LineInkNode

internal inline fun SceneState.readDecorations(buf: ByteBuffer) {}
internal inline fun SceneNode.removeDecorations() {}
internal inline fun ExactFieldHost.syncDecorations(binding: ExactFieldHost.FieldBinding) {}
