package exact.local.clock

import exact.android.ExactModuleContext

suspend fun now(context: ExactModuleContext): Double = 21.0

suspend fun after(context: ExactModuleContext, last: Reading): Reading =
    Reading(last.zone, last.at + 1, !last.exact)

suspend fun move(context: ExactModuleContext, card: ExactId_Card, destination: ExactId_Deck): Moved =
    Moved(card, destination, null, listOf(card, ExactId_Card(card.value + "0")))

suspend fun copy(context: ExactModuleContext, photo: ByteArray, mask: ByteArray?, title: String): Copy = Copy(photo, mask, title)
