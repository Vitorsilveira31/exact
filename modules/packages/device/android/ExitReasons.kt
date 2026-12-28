package exact.modules.exact_device

import android.app.ActivityManager
import android.app.ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND
import android.app.Application
import android.app.ApplicationExitInfo
import android.os.Build
import exact.android.ExactModuleContext

private const val NEWEST = 16

/**
 * What the system keeps about the ends of the app's main process, newest first. It keeps nothing
 * before API 30.
 *
 * A record does not name the version of the app that ended. Only one made since the APK was last
 * installed is known to be of the installed version, so an older one has an empty `version`.
 */
internal suspend fun exitReasons(context: ExactModuleContext): List<ExitReason> {
    if (Build.VERSION.SDK_INT < 30) return emptyList()
    val app = checkNotNull(context.androidContext)
    val manager = app.getSystemService(ActivityManager::class.java) ?: return emptyList()
    val installed = app.packageManager.getPackageInfo(app.packageName, 0)
    val process = Application.getProcessName()
    return manager.getHistoricalProcessExitReasons(app.packageName, 0, 0)
        .filter { it.processName == process }
        .take(NEWEST)
        .map { exit ->
            val (reason, detail) = ended(exit.reason, exit.status)
            // An update ends the version that it replaces, sometimes after its install time.
            // Before API 34 it has the same reason as a swipe.
            val update = if (Build.VERSION.SDK_INT < 34) ApplicationExitInfo.REASON_USER_REQUESTED
                else ApplicationExitInfo.REASON_PACKAGE_UPDATED
            val current = exit.timestamp >= installed.lastUpdateTime && exit.reason != update
            ExitReason(
                at = exit.timestamp,
                reason = reason,
                foreground = exit.importance.takeIf { it > 0 }?.let { it == IMPORTANCE_FOREGROUND },
                version = if (current) installed.versionName.orEmpty() else "",
                detail = detail,
            )
        }
}

/** The package's reason for an exit, and Android's own code. */
private fun ended(reason: Int, status: Int): Pair<String, String> = when (reason) {
    ApplicationExitInfo.REASON_EXIT_SELF -> "other" to "REASON_EXIT_SELF"
    // The system's low-memory killer also sends SIGKILL on a device that cannot report it.
    ApplicationExitInfo.REASON_SIGNALED -> {
        val name = signal(status) ?: "REASON_SIGNALED"
        // A fault does not raise these. It raises every other signal that `signal` names.
        (if (name in setOf("SIGQUIT", "SIGKILL", "SIGTERM", "REASON_SIGNALED")) "system" else "native-crash") to name
    }
    ApplicationExitInfo.REASON_LOW_MEMORY -> "memory" to "REASON_LOW_MEMORY"
    ApplicationExitInfo.REASON_CRASH -> "crash" to "REASON_CRASH"
    ApplicationExitInfo.REASON_CRASH_NATIVE -> "native-crash" to (signal(status) ?: "REASON_CRASH_NATIVE")
    ApplicationExitInfo.REASON_ANR -> "not-responding" to "REASON_ANR"
    ApplicationExitInfo.REASON_INITIALIZATION_FAILURE -> "system" to "REASON_INITIALIZATION_FAILURE"
    ApplicationExitInfo.REASON_PERMISSION_CHANGE -> "system" to "REASON_PERMISSION_CHANGE"
    ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE -> "system" to "REASON_EXCESSIVE_RESOURCE_USAGE"
    ApplicationExitInfo.REASON_USER_REQUESTED -> "user" to "REASON_USER_REQUESTED"
    ApplicationExitInfo.REASON_USER_STOPPED -> "system" to "REASON_USER_STOPPED"
    ApplicationExitInfo.REASON_DEPENDENCY_DIED -> "system" to "REASON_DEPENDENCY_DIED"
    ApplicationExitInfo.REASON_OTHER -> "system" to "REASON_OTHER"
    ApplicationExitInfo.REASON_FREEZER -> "system" to "REASON_FREEZER"
    ApplicationExitInfo.REASON_PACKAGE_STATE_CHANGE -> "system" to "REASON_PACKAGE_STATE_CHANGE"
    ApplicationExitInfo.REASON_PACKAGE_UPDATED -> "system" to "REASON_PACKAGE_UPDATED"
    // Android 37.2 added these.
    17 -> "memory" to "REASON_MEMORY_LIMITER"
    18 -> "system" to "REASON_ANOMALY"
    ApplicationExitInfo.REASON_UNKNOWN -> "other" to "REASON_UNKNOWN"
    else -> "other" to "reason $reason"
}

/** Linux has the same numbers on every ABI that Android runs on. */
private fun signal(number: Int): String? = when (number) {
    3 -> "SIGQUIT"
    4 -> "SIGILL"
    5 -> "SIGTRAP"
    6 -> "SIGABRT"
    7 -> "SIGBUS"
    8 -> "SIGFPE"
    9 -> "SIGKILL"
    11 -> "SIGSEGV"
    15 -> "SIGTERM"
    16 -> "SIGSTKFLT"
    31 -> "SIGSYS"
    else -> null
}
