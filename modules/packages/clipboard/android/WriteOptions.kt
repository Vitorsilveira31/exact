package exact.modules.exact_clipboard

import android.content.ClipData
import android.content.ClipboardManager
import android.os.PersistableBundle

/** The key for ClipDescription.EXTRA_IS_SENSITIVE also works with SDKs before API 33. */
private const val IS_SENSITIVE = "android.content.extra.IS_SENSITIVE"

internal fun writeClip(manager: ClipboardManager, clip: ClipData, sensitive: Boolean?, expiresIn: Double?): Boolean {
    require(expiresIn == null) { "Android has no expiry to set" }
    if (sensitive == true) {
        clip.description.extras = PersistableBundle().apply { putBoolean(IS_SENSITIVE, true) }
    }
    return writeClip(manager, clip)
}
