package exact.android

import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.os.Build
import android.view.Window
import android.view.WindowManager
import java.nio.ByteBuffer
import kotlin.math.roundToInt

internal const val DIALOG_BACKDROPS = true

/** The `::backdrop` of a dialog: its colour in the current scheme, and a blur in layout units. */
internal data class DialogBackdrop(val argb: Int, val blur: Float)

internal fun readDialogBackdrop(buf: ByteBuffer): DialogBackdrop? {
    check(buf.hasRemaining()) { "truncated EXDG backdrop" }
    if (buf.get().toInt() == 0) return null
    check(buf.remaining() >= 8) { "truncated EXDG backdrop" }
    return DialogBackdrop(buf.int, buf.float)
}

/**
 * Cover the page behind a dialog. The system dims in black alone, so a `::backdrop` is the
 * background of the dialog's window instead. It fades with the window, and TalkBack finds no view
 * in it. [amount] is below its default while a Back gesture moves the dialog away.
 */
internal fun Window.dim(amount: Float, spec: ExactDialogHost.DialogSpec) {
    val backdrop = spec.backdrop
    // A floating window casts its shadow through a translucent background.
    if (backdrop != null) setElevation(0f)
    val dim = if (backdrop == null) amount else 0f
    if (attributes.dimAmount != dim) setDimAmount(dim)
    val argb = backdrop?.argb ?: Color.TRANSPARENT
    val alpha = (argb ushr 24) * amount / ExactDialogHost.DEFAULT_SHEET_DIM
    setBackgroundDrawable(ColorDrawable((argb and 0xFFFFFF) or (alpha.roundToInt() shl 24)))
    if (Build.VERSION.SDK_INT < 31) return
    // The system leaves the blur out while `isCrossWindowBlurEnabled` is false.
    val radius = ((backdrop?.blur ?: 0f) * context.resources.displayMetrics.density).roundToInt()
    val current = attributes
    val flag = WindowManager.LayoutParams.FLAG_BLUR_BEHIND
    val flags = if (radius > 0) current.flags or flag else current.flags and flag.inv()
    if (current.blurBehindRadius == radius && current.flags == flags) return
    current.flags = flags
    current.blurBehindRadius = radius
    attributes = current
}
