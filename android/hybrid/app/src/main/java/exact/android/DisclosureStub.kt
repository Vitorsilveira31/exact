@file:Suppress("UNUSED_PARAMETER")
package exact.android

internal const val DISCLOSURES = false

internal typealias DisclosureHost = Any
internal fun SceneState.openerOf(id: Int): SceneNode? = null
internal fun ExactFieldHost.dropClosed(all: Boolean = false) {}
internal fun ExactFieldHost.closeEditors(live: Set<Int>, canvas: ExactCanvasView?) {}
internal fun ExactFieldHost.reopen(id: Int) {}
