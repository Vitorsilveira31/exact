package exact.modules.exact_passkeys

import androidx.credentials.GetCredentialRequest
import androidx.credentials.GetPublicKeyCredentialOption

// Keep the platform callback and its exception type. AndroidX supplies the request metadata.
internal fun immediateRequest(options: String): android.credentials.GetCredentialRequest? {
    val request = GetCredentialRequest.Builder()
        .addCredentialOption(GetPublicKeyCredentialOption(options))
        .setPreferImmediatelyAvailableCredentials(true)
        .build()
    return requestOptions(options, GetCredentialRequest.getRequestMetadataBundle(request))
}
