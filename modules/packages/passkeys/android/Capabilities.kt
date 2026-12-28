package exact.modules.exact_passkeys

import android.app.Activity
import android.app.KeyguardManager
import android.credentials.GetCredentialException
import android.credentials.PrepareGetCredentialResponse
import android.os.CancellationSignal
import android.os.OutcomeReceiver
import exact.android.ExactModuleContext
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.coroutines.resume
import kotlin.coroutines.suspendCoroutine

internal suspend fun getClientCapabilities(context: ExactModuleContext, options: String?): PasskeyCapabilities {
    val activity = context.androidContext as? Activity
    val secure = activity?.getSystemService(KeyguardManager::class.java)?.isDeviceSecure
    fun answer(type: String? = null) = PasskeyCapabilities(
        deviceSecure = secure,
        preparationError = type,
        providerConfigured = null,
        userVerifyingPlatformAuthenticator = null,
    )
    if (activity == null || options.isNullOrBlank()) return answer()
    val service = manager(context) ?: return answer()
    return suspendCoroutine { continuation ->
        val signal = CancellationSignal()
        val waiting = AtomicBoolean(true)
        fun finish(result: PasskeyCapabilities) {
            if (waiting.compareAndSet(true, false)) continuation.resume(result)
        }
        context.onStop {
            signal.cancel()
            finish(answer())
        }
        if (!waiting.get()) return@suspendCoroutine
        val receiver = object : OutcomeReceiver<PrepareGetCredentialResponse, GetCredentialException> {
            // Preparation can succeed even if there is nothing to offer.
            override fun onResult(result: PrepareGetCredentialResponse) = finish(answer())
            override fun onError(error: GetCredentialException) {
                val type = when (error.type) {
                    GetCredentialException.TYPE_NO_CREDENTIAL,
                    GetCredentialException.TYPE_INTERRUPTED, GetCredentialException.TYPE_USER_CANCELED,
                    GetCredentialException.TYPE_UNKNOWN -> error.type
                    else -> null
                }
                finish(answer(type))
            }
        }
        runCatching {
            service.prepareGetCredential(requestOptions(options), signal, activity.mainExecutor, receiver)
        }.onFailure { finish(answer()) }
    }
}
