package android.content

import android.app.KeyguardManager
import android.content.pm.PackageManager
import android.hardware.biometrics.BiometricManager
import android.hardware.biometrics.BiometricPrompt
import java.util.concurrent.Executor

open class Context {
    val keyguard = KeyguardManager()
    val biometrics = BiometricManager()
    val packageManager = PackageManager()
    val prompts = mutableListOf<BiometricPrompt>()
    val mainExecutor = Executor { it.run() }

    @Suppress("UNCHECKED_CAST")
    fun <T> getSystemService(type: Class<T>): T = listOf(keyguard, biometrics).single(type::isInstance) as T
}
