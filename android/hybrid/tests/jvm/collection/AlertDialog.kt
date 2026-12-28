package android.app

import exact.android.ExactActivity

object AlertDialog {
    class Builder(private val activity: ExactActivity) {
        fun setMessage(why: String) = apply { activity.message = why }
        fun setPositiveButton(id: Int, listener: Any?) = apply {
            check(id == android.R.string.ok && listener == null)
        }
        fun setOnDismissListener(action: (Any?) -> Unit) = apply {
            activity.dismiss = { action(null) }
        }
        fun show() { activity.shown = true }
    }
}
