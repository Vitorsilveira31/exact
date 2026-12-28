@file:Suppress("UNUSED_PARAMETER", "UnusedReceiverParameter")
package exact.android

import android.view.Window
import java.nio.ByteBuffer

internal const val DIALOG_BACKDROPS = false

internal typealias DialogBackdrop = Unit

internal fun readDialogBackdrop(buf: ByteBuffer): DialogBackdrop? = null

internal fun Window.dim(amount: Float, dialog: Any) = Unit
