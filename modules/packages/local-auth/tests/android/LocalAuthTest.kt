package exact.android

import android.app.Activity
import android.content.pm.PackageManager.Companion.FEATURE_FACE
import android.content.pm.PackageManager.Companion.FEATURE_FINGERPRINT
import android.content.pm.PackageManager.Companion.FEATURE_IRIS
import android.hardware.biometrics.BiometricManager.Authenticators
import android.hardware.biometrics.BiometricPrompt
import android.os.Build
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import kotlin.coroutines.*

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/local-auth"

private class Asking(val android: Activity = Activity()) {
    val context = ExactModuleContext(androidContext = android)
    var answer: Result<ByteArray>? = null

    fun call(name: String, arguments: ByteArray) = apply {
        val invoke = suspend {
            GeneratedLocalCalls().invoke(context, ID, name, arguments) { _, _, _, _ -> error("view") }
        }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) {
            check(answer == null) { "a second reply" }
            answer = it
        })
    }

    fun ask(reason: String = "Show your recovery phrase", secret: String? = null) = call("authenticate", Answer().run {
        list(listOf(reason), 1) {
            record(2) {
                text(it)
                option(secret) { name -> text(name) }
            }
        }
        finish()
    })

    val prompt get() = android.prompts.single()

    fun ended(status: String, method: String? = null) {
        val value = Arguments(checkNotNull(answer) { "no answer" }.getOrThrow())
        val found = value.record(2) { value.option { value.text() }.let { value.text() to it } }
        value.end()
        check(found == status to method) { "expected $status $method, got $found" }
    }
}

private fun ability(android: Activity): Triple<Boolean, String, String?> {
    val value = Arguments(Asking(android).call("canAuthenticate", byteArrayOf(6, 0, 0, 0, 0)).answer!!.getOrThrow())
    check(android.prompts.isEmpty()) { "reading asked the person" }
    return value.record(3) { Triple(value.boolean(), value.text(), value.option { value.text() }) }.also { value.end() }
}

private fun device(secure: Boolean = true, enrolled: Int = 0, vararg sensors: String = arrayOf(FEATURE_FINGERPRINT)) =
    Activity().also {
        it.keyguard.isDeviceSecure = secure
        it.biometrics.enrolled = enrolled
        it.packageManager.sensors = sensors.toSet()
    }

fun main() {
    val calls = GeneratedLocalCalls()
    check(calls.presentation(ID, "authenticate") != null) { "a prompt needs a press" }
    check(calls.presentation(ID, "canAuthenticate") == null) { "reading needs no press" }

    val weak = Authenticators.BIOMETRIC_WEAK
    val strong = Authenticators.BIOMETRIC_STRONG
    check(ability(device(secure = false)) == Triple(false, "none", null))
    check(ability(device()) == Triple(true, "none", null)) { "named a sensor that nobody enrolled" }
    // The prompt asks this person for the passcode.
    check(ability(device(enrolled = weak, sensors = arrayOf(FEATURE_FACE))) == Triple(true, "weak-class2", null))
    for ((feature, type) in listOf(FEATURE_FACE to "face", FEATURE_FINGERPRINT to "fingerprint", FEATURE_IRIS to "iris")) {
        check(ability(device(enrolled = strong, sensors = arrayOf(feature))) == Triple(true, "strong-class3", type))
    }
    val both = device(enrolled = strong, sensors = arrayOf(FEATURE_FACE, FEATURE_FINGERPRINT))
    check(ability(both) == Triple(true, "strong-class3", null)) { "guessed between two sensors" }

    val open = Asking(device(secure = false)).ask()
    open.ended("unavailable")
    check(open.android.prompts.isEmpty()) { "a device without a passcode was asked" }
    for (reason in listOf(" ", "é".repeat(129))) {
        val refused = Asking().ask(reason)
        check(refused.answer!!.isFailure && refused.android.prompts.isEmpty()) { "accepted a bad reason" }
    }
    // The Android store keeps no name behind a presence policy, so no prompt unlocks one.
    val kept = Asking().ask(secret = "vault.key")
    check(kept.answer!!.isFailure && kept.android.prompts.isEmpty()) { "unlocked a kept name" }

    for ((type, method) in listOf(1 to "passcode", 2 to "biometry", 0 to null)) {
        val asking = Asking().ask()
        check(asking.prompt.title == "Show your recovery phrase")
        check(asking.prompt.authenticators == Authenticators.BIOMETRIC_STRONG or Authenticators.DEVICE_CREDENTIAL)
        asking.prompt.callback.onAuthenticationFailed()
        check(asking.answer == null) { "one rejected finger ended the prompt" }
        asking.prompt.callback.onAuthenticationSucceeded(BiometricPrompt.AuthenticationResult(type))
        asking.ended("authenticated", method)
    }
    for ((code, status) in listOf(
        5 to "cancelled", 10 to "cancelled", 7 to "locked-out", 9 to "locked-out",
        1 to "unavailable", 11 to "unavailable", 12 to "unavailable", 14 to "unavailable", 3 to "failed",
    )) {
        val asking = Asking().ask()
        asking.prompt.callback.onAuthenticationError(code, null)
        asking.ended(status)
    }

    // The screen that asked is gone: its prompt closes, and a late success unlocks nothing.
    val left = Asking().ask()
    left.context.close()
    check(left.prompt.cancel.isCanceled) { "the prompt outlived its call" }
    left.prompt.callback.onAuthenticationSucceeded(BiometricPrompt.AuthenticationResult(1))
    left.ended("cancelled")

    Build.VERSION.SDK_INT = 29
    check(ability(device(enrolled = strong)) == Triple(true, "weak-class2", "fingerprint"))
    val old = Asking().ask()
    check(old.prompt.credential) { "Android 10 offered no passcode" }
    old.prompt.callback.onAuthenticationSucceeded(BiometricPrompt.AuthenticationResult(1))
    old.ended("authenticated")
}
