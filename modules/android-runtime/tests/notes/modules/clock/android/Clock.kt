package exact.local.clock

import exact.android.ExactModuleContext

suspend fun now(context: ExactModuleContext): Double = 21.0

suspend fun after(context: ExactModuleContext, last: Reading): Reading =
    Reading(last.zone, last.at + 1, !last.exact)
