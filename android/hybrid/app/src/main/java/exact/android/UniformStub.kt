@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.graphics.Canvas

// UNIFORM guards each call.
internal const val UNIFORM = false
internal typealias UniformPage = Unit

// The scene asks for its page in every app, and a build leaves this class out.
@Suppress("NOTHING_TO_INLINE")
internal inline fun uniformPage() {}
internal fun UniformPage.join(session: Long) {}
internal fun UniformPage.close() {}
internal fun UniformPage.draw(view: ExactCanvasView, canvas: Canvas, ground: Int) = false
internal fun UniformPage.body(view: ExactCanvasView, canvas: Canvas, node: SceneNode) = false
