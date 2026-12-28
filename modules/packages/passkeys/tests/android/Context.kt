package android.content

import android.app.KeyguardManager
import android.credentials.CredentialManager

open class Context {
    /** Null on a device without the service. */
    var credentials: CredentialManager? = CredentialManager()

    val updates = androidx.credentials.CredentialManager()
    val keyguard = KeyguardManager()

    @Suppress("UNCHECKED_CAST")
    fun <T> getSystemService(type: Class<T>): T? = when (type) {
        CredentialManager::class.java -> credentials
        KeyguardManager::class.java -> keyguard
        else -> error("Unexpected service")
    } as T?
}
