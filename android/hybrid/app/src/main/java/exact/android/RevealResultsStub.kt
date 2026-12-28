@file:Suppress("UNUSED_PARAMETER")
package exact.android

internal const val REVEAL_RESULTS = false
internal typealias RevealResults = Unit

internal fun ExactCanvasView.followReveal(ticket: Int, look: () -> List<ListStep>?, reveal: () -> Unit) {}
