package androidx.credentials

import android.os.Bundle

class GetPublicKeyCredentialOption(val json: String)

class GetCredentialRequest(val immediate: Boolean) {
    class Builder {
        private var immediate = false
        fun addCredentialOption(option: GetPublicKeyCredentialOption) = apply { check(option.json.contains("rpId")) }
        fun setPreferImmediatelyAvailableCredentials(value: Boolean) = apply { immediate = value }
        fun build() = GetCredentialRequest(immediate)
    }

    companion object {
        fun getRequestMetadataBundle(request: GetCredentialRequest) = Bundle().apply {
            values["androidx.credentials.BUNDLE_KEY_PREFER_IMMEDIATELY_AVAILABLE_CREDENTIALS"] = request.immediate
        }
    }
}
