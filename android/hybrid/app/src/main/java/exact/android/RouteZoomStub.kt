@file:Suppress("UNUSED_PARAMETER", "UnusedReceiverParameter")

package exact.android

import exact.android.ExactPredictiveBack.StackFrame
import java.nio.ByteBuffer

/** An app whose pages name no `navigationSource` pays for no zoom. */
internal const val ROUTE_ZOOM = false
internal const val ROUTE_ZOOM_MS = 0L
internal typealias RouteZoom = Any

internal inline fun SceneState.readRouteSources(buf: ByteBuffer) {}
internal inline val PredictiveBackController.zooming get() = false
internal inline fun <T> PredictiveBackController.growing(
    scene: SceneState, page: T?, before: LongArray, density: Float, width: Float, height: Float,
): T? = null
internal inline fun PredictiveBackController.zoomFrame(remaining: Float, width: Float, height: Float): StackFrame? = null
internal inline fun PredictiveBackController.endZoom() {}
