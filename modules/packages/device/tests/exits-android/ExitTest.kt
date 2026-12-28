package exact.android.exits

import android.app.ApplicationExitInfo
import android.content.Context
import android.content.pm.PackageInfo
import android.os.Build
import exact.android.ExactModuleContext
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import kotlin.coroutines.*

private data class Exit(
    val at: Long, val reason: String, val detail: String, val foreground: Boolean? = true, val version: String = "1.2.0",
)

private fun read(android: Context): List<Exit> {
    val calls = GeneratedLocalCalls()
    check(calls.presentation("local/@exact/device", "exitReasons") == null)
    var answer: Result<ByteArray>? = null
    val invoke = suspend {
        val context = ExactModuleContext(androidContext = android)
        calls.invoke(context, "local/@exact/device", "exitReasons", byteArrayOf(6, 0, 0, 0, 0)) { _, _, _, _ -> error("view") }
    }
    invoke.startCoroutine(Continuation(EmptyCoroutineContext) { answer = it })
    return Arguments(answer!!.getOrThrow()).run {
        list(16) {
            record(5) {
                val at = integer()
                val detail = text()
                val foreground = option { boolean() }
                Exit(at, text(), detail, foreground, text())
            }
        }.also { end() }
    }
}

fun main() {
    val android = Context()
    val exits = checkNotNull(android.activity).exits
    check(read(Context(null)).isEmpty())
    fun expect(vararg expected: Exit) = read(android).let {
        check(it == expected.toList()) { "expected ${expected.toList()}, got $it" }
    }
    expect()

    // Every reason, at the number that the system writes, and one that is not known.
    val reasons = listOf(
        "other" to "REASON_UNKNOWN", "other" to "REASON_EXIT_SELF", "system" to "REASON_SIGNALED",
        "memory" to "REASON_LOW_MEMORY", "crash" to "REASON_CRASH", "native-crash" to "REASON_CRASH_NATIVE",
        "not-responding" to "REASON_ANR", "system" to "REASON_INITIALIZATION_FAILURE",
        "system" to "REASON_PERMISSION_CHANGE", "system" to "REASON_EXCESSIVE_RESOURCE_USAGE",
        "user" to "REASON_USER_REQUESTED", "system" to "REASON_USER_STOPPED", "system" to "REASON_DEPENDENCY_DIED",
        "system" to "REASON_OTHER", "system" to "REASON_FREEZER", "system" to "REASON_PACKAGE_STATE_CHANGE",
        "system" to "REASON_PACKAGE_UPDATED", "memory" to "REASON_MEMORY_LIMITER", "system" to "REASON_ANOMALY",
        "other" to "reason 19",
    )
    for ((number, ended) in reasons.withIndex()) {
        exits.clear()
        exits.add(ApplicationExitInfo(2_000, number))
        // An update ends the version before the installed one.
        expect(Exit(2_000, ended.first, ended.second, version = if (number == 16) "" else "1.2.0"))
    }
    // Only a signal that a fault raises is a crash. The provider does not name signal 1.
    val signals = mapOf(
        1 to ("system" to "REASON_SIGNALED"), 3 to ("system" to "SIGQUIT"), 6 to ("native-crash" to "SIGABRT"),
        9 to ("system" to "SIGKILL"), 11 to ("native-crash" to "SIGSEGV"),
    )
    for ((status, ended) in signals) {
        exits.clear()
        exits.add(ApplicationExitInfo(2_000, ApplicationExitInfo.REASON_SIGNALED, status))
        expect(Exit(2_000, ended.first, ended.second))
    }

    // The version of an exit is known only since the last install.
    exits.clear()
    exits.add(ApplicationExitInfo(1_000, ApplicationExitInfo.REASON_CRASH, importance = 400))
    exits.add(ApplicationExitInfo(999, ApplicationExitInfo.REASON_CRASH_NATIVE, status = 6, importance = 0))
    expect(
        Exit(1_000, "crash", "REASON_CRASH", foreground = false),
        Exit(999, "native-crash", "SIGABRT", foreground = null, version = ""),
    )
    android.packageManager.installed = PackageInfo(null, 1_000)
    check(read(android).all { it.version == "" })

    // Before Android 14 the end of the replaced version can look like a swipe after the install.
    android.packageManager.installed = PackageInfo("1.2.0", 1_000)
    exits.clear()
    exits.add(ApplicationExitInfo(1_001, ApplicationExitInfo.REASON_USER_REQUESTED))
    exits.add(ApplicationExitInfo(1_000, ApplicationExitInfo.REASON_CRASH))
    for ((sdk, version) in mapOf(33 to "", 34 to "1.2.0")) {
        Build.VERSION.SDK_INT = sdk
        expect(Exit(1_001, "user", "REASON_USER_REQUESTED", version = version), Exit(1_000, "crash", "REASON_CRASH"))
    }

    // A second process of the app takes no place among the 16.
    exits.clear()
    for (at in 40L downTo 1L) {
        val process = if (at % 2 == 0L) "dev.exact.exits" else "dev.exact.exits:sync"
        exits.add(ApplicationExitInfo(at, ApplicationExitInfo.REASON_CRASH, processName = process))
    }
    check(read(android).map { it.at } == (40L downTo 10L step 2).toList())

    Build.VERSION.SDK_INT = 29
    expect()
}
