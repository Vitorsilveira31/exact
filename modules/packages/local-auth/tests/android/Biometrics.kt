package android.hardware.biometrics

import android.content.Context
import android.os.Build.VERSION.SDK_INT
import android.os.CancellationSignal
import java.util.concurrent.Executor

class BiometricManager {
    companion object { const val BIOMETRIC_SUCCESS = 0 }

    object Authenticators {
        const val BIOMETRIC_STRONG = 0x000F
        const val BIOMETRIC_WEAK = 0x00FF
        const val DEVICE_CREDENTIAL = 0x8000
    }

    var enrolled = 0
    fun canAuthenticate() = if (enrolled != 0) BIOMETRIC_SUCCESS else 11
    fun canAuthenticate(kind: Int) = if (enrolled != 0 && kind and enrolled == enrolled) BIOMETRIC_SUCCESS else 11
}

class BiometricPrompt(val title: CharSequence, val authenticators: Int, val credential: Boolean, private val android: Context) {
    companion object {
        const val AUTHENTICATION_RESULT_TYPE_DEVICE_CREDENTIAL = 1
        const val AUTHENTICATION_RESULT_TYPE_BIOMETRIC = 2
        const val BIOMETRIC_ERROR_HW_UNAVAILABLE = 1
        const val BIOMETRIC_ERROR_CANCELED = 5
        const val BIOMETRIC_ERROR_LOCKOUT = 7
        const val BIOMETRIC_ERROR_LOCKOUT_PERMANENT = 9
        const val BIOMETRIC_ERROR_USER_CANCELED = 10
        const val BIOMETRIC_ERROR_NO_BIOMETRICS = 11
        const val BIOMETRIC_ERROR_HW_NOT_PRESENT = 12
        const val BIOMETRIC_ERROR_NO_DEVICE_CREDENTIAL = 14
    }

    class AuthenticationResult(private val type: Int) {
        val authenticationType: Int
            get() {
                check(SDK_INT >= 30) { "Android 10 has no authentication type" }
                return type
            }
    }

    abstract class AuthenticationCallback {
        open fun onAuthenticationError(code: Int, message: CharSequence?) = Unit
        open fun onAuthenticationFailed() = Unit
        open fun onAuthenticationSucceeded(result: AuthenticationResult) = Unit
    }

    class Builder(private val android: Context) {
        private var title: CharSequence = ""
        private var authenticators = 0
        private var credential = false
        fun setTitle(text: CharSequence) = apply { title = text }
        fun setAllowedAuthenticators(kinds: Int) = apply {
            check(SDK_INT >= 30) { "Android 10 has no authenticator choice" }
            authenticators = kinds
        }
        fun setDeviceCredentialAllowed(allowed: Boolean) = apply { credential = allowed }
        fun build() = BiometricPrompt(title, authenticators, credential, android)
    }

    lateinit var callback: AuthenticationCallback
    lateinit var cancel: CancellationSignal

    fun authenticate(cancel: CancellationSignal, executor: Executor, callback: AuthenticationCallback) {
        this.cancel = cancel
        this.callback = callback
        android.prompts.add(this)
    }
}
