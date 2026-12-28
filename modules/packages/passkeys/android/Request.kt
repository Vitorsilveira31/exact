package exact.modules.exact_passkeys

import android.credentials.CredentialManager
import android.credentials.CredentialOption
import android.credentials.GetCredentialRequest
import android.os.Build
import android.os.Bundle
import exact.android.ExactModuleContext

// Password managers read the bundles that the androidx.credentials library writes.
internal const val FORMAT = "androidx.credentials"
internal const val PASSKEY = "$FORMAT.TYPE_PUBLIC_KEY_CREDENTIAL"
internal const val KEY = "$FORMAT.BUNDLE_KEY"

internal fun manager(context: ExactModuleContext): CredentialManager? {
    if (Build.VERSION.SDK_INT < 34) return null
    return checkNotNull(context.androidContext).getSystemService(CredentialManager::class.java)
}

internal fun bundle(subtype: String, options: String) = Bundle().apply {
    putString("${KEY}_SUBTYPE", "$FORMAT.BUNDLE_VALUE_SUBTYPE_$subtype")
    putString("${KEY}_REQUEST_JSON", options)
}

internal fun requestOptions(options: String, metadata: Bundle = Bundle()): GetCredentialRequest {
    val data = bundle("GET_PUBLIC_KEY_CREDENTIAL_OPTION", options)
    return GetCredentialRequest.Builder(metadata)
        .addCredentialOption(CredentialOption.Builder(PASSKEY, data, data).build())
        .build()
}
