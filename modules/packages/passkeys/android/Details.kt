package exact.modules.exact_passkeys

import android.os.Build
import androidx.credentials.CredentialManager
import androidx.credentials.SignalCurrentUserDetailsRequest
import exact.android.ExactModuleContext
import java.util.Base64
import kotlin.coroutines.cancellation.CancellationException
import org.json.JSONObject

internal suspend fun signalCurrentUserDetails(
    context: ExactModuleContext, displayName: String?, name: String, rpId: String, userId: String,
): PasskeyUpdate {
    val app = context.androidContext
    if (Build.VERSION.SDK_INT < 34 || app == null || displayName == null) return PasskeyUpdate("unknown")
    if (rpId.isBlank() || !isHandle(userId)) return PasskeyUpdate("refused")
    val json = JSONObject().put("rpId", rpId).put("userId", userId)
        .put("name", name).put("displayName", displayName)
    val request = try {
        SignalCurrentUserDetailsRequest(json.toString())
    } catch (_: IllegalArgumentException) {
        return PasskeyUpdate("refused")
    }
    return try {
        CredentialManager.create(app).signalCredentialState(request)
        PasskeyUpdate("submitted")
    } catch (error: CancellationException) {
        throw error
    } catch (_: Exception) {
        // The message can name the account.
        PasskeyUpdate("unknown")
    }
}

/** WebAuthn's user handle: 1 to 64 bytes in unpadded base64url, written the one way that encodes them. */
private fun isHandle(text: String): Boolean = try {
    val bytes = Base64.getUrlDecoder().decode(text)
    bytes.size in 1..64 && Base64.getUrlEncoder().withoutPadding().encodeToString(bytes) == text
} catch (_: IllegalArgumentException) {
    false
}
