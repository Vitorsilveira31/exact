package exact.modules.exact_local_auth

import android.annotation.SuppressLint
import android.app.KeyguardManager
import android.content.Context
import android.content.pm.PackageManager
import android.hardware.biometrics.BiometricManager
import android.hardware.biometrics.BiometricManager.Authenticators
import android.hardware.biometrics.BiometricPrompt
import android.os.Build
import android.os.CancellationSignal
import exact.android.ExactModuleContext
import kotlin.coroutines.resume
import kotlin.coroutines.suspendCoroutine

private fun secured(android: Context) = android.getSystemService(KeyguardManager::class.java).isDeviceSecure

@SuppressLint("MissingPermission")
internal suspend fun canAuthenticate(context: ExactModuleContext): LocalAuthCapabilities {
    val android = checkNotNull(context.androidContext)
    val manager = android.getSystemService(BiometricManager::class.java)
    fun enrolled(kind: Int) = manager.canAuthenticate(kind) == BiometricManager.BIOMETRIC_SUCCESS
    @Suppress("DEPRECATION")
    val biometry = when {
        Build.VERSION.SDK_INT < Build.VERSION_CODES.R ->
            // Android 10 does not tell the strength, so report the weaker one.
            if (manager.canAuthenticate() == BiometricManager.BIOMETRIC_SUCCESS) "weak-class2" else "none"
        enrolled(Authenticators.BIOMETRIC_STRONG) -> "strong-class3"
        enrolled(Authenticators.BIOMETRIC_WEAK) -> "weak-class2"
        else -> "none"
    }
    // From Android 11 the prompt takes no weak biometry.
    val asks = biometry == "strong-class3" || (Build.VERSION.SDK_INT < Build.VERSION_CODES.R && biometry != "none")
    return LocalAuthCapabilities(
        available = secured(android),
        biometry = biometry,
        biometryType = if (asks) sensor(android.packageManager) else null,
    )
}

/** Android does not say which sensor is enrolled, so a device with several has no answer. */
private fun sensor(device: PackageManager) = listOf(
    PackageManager.FEATURE_FACE to "face",
    PackageManager.FEATURE_FINGERPRINT to "fingerprint",
    PackageManager.FEATURE_IRIS to "iris",
).filter { device.hasSystemFeature(it.first) }.singleOrNull()?.second

/**
 * Runs on the main thread, and the host lets one prompt hold the screen. The Android store keeps
 * no name behind a presence policy yet, so `secret` is refused.
 */
@SuppressLint("MissingPermission")
internal suspend fun authenticate(context: ExactModuleContext, reason: String, secret: String?): LocalAuthResult {
    require(reason.isNotBlank() && reason.toByteArray().size <= 256) { "Give a reason of at most 256 bytes" }
    require(secret == null) { "Android keeps no secret behind a presence policy yet; leave out `secret`" }
    val android = checkNotNull(context.androidContext)
    // Without a passcode the prompt cannot offer one.
    if (!secured(android)) return LocalAuthResult(method = null, status = "unavailable")
    val builder = BiometricPrompt.Builder(android).setTitle(reason)
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
        builder.setAllowedAuthenticators(Authenticators.BIOMETRIC_STRONG or Authenticators.DEVICE_CREDENTIAL)
    } else {
        @Suppress("DEPRECATION") builder.setDeviceCredentialAllowed(true)
    }
    val prompt = builder.build()
    val cancel = CancellationSignal()
    return suspendCoroutine { reply ->
        var open = true
        fun finish(status: String, method: String? = null) {
            if (!open) return
            open = false
            reply.resume(LocalAuthResult(method = method, status = status))
        }
        context.onStop {
            finish("cancelled")
            cancel.cancel()
        }
        // A call retired before this ran has its reply already.
        if (!open) return@suspendCoroutine
        prompt.authenticate(cancel, android.mainExecutor, object : BiometricPrompt.AuthenticationCallback() {
            override fun onAuthenticationSucceeded(result: BiometricPrompt.AuthenticationResult) =
                finish("authenticated", method(result))

            // One rejected finger or face is not the end: the prompt stays open.
            override fun onAuthenticationError(code: Int, message: CharSequence?) = finish(ending(code))
        })
    }
}

private fun method(result: BiometricPrompt.AuthenticationResult) = when {
    Build.VERSION.SDK_INT < Build.VERSION_CODES.R -> null
    result.authenticationType == BiometricPrompt.AUTHENTICATION_RESULT_TYPE_BIOMETRIC -> "biometry"
    result.authenticationType == BiometricPrompt.AUTHENTICATION_RESULT_TYPE_DEVICE_CREDENTIAL -> "passcode"
    else -> null
}

private fun ending(code: Int) = when (code) {
    BiometricPrompt.BIOMETRIC_ERROR_CANCELED,
    BiometricPrompt.BIOMETRIC_ERROR_USER_CANCELED,
    -> "cancelled"
    BiometricPrompt.BIOMETRIC_ERROR_LOCKOUT,
    BiometricPrompt.BIOMETRIC_ERROR_LOCKOUT_PERMANENT,
    -> "locked-out"
    BiometricPrompt.BIOMETRIC_ERROR_HW_NOT_PRESENT,
    BiometricPrompt.BIOMETRIC_ERROR_HW_UNAVAILABLE,
    BiometricPrompt.BIOMETRIC_ERROR_NO_BIOMETRICS,
    BiometricPrompt.BIOMETRIC_ERROR_NO_DEVICE_CREDENTIAL,
    -> "unavailable"
    else -> "failed"
}
