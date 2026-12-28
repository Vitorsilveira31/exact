package android.app

/** The system's list. The test fills it, newest first as Android gives it. */
class ActivityManager {
    object RunningAppProcessInfo { const val IMPORTANCE_FOREGROUND = 100 }

    val exits = mutableListOf<ApplicationExitInfo>()

    fun getHistoricalProcessExitReasons(name: String, pid: Int, most: Int): List<ApplicationExitInfo> {
        check(name == "dev.exact.exits" && pid == 0)
        return if (most == 0) exits else exits.take(most)
    }
}

object Application {
    fun getProcessName() = "dev.exact.exits"
}

class ApplicationExitInfo(
    val timestamp: Long,
    val reason: Int,
    val status: Int = 0,
    val importance: Int = 100,
    val processName: String = "dev.exact.exits",
) {
    companion object {
        const val REASON_UNKNOWN = 0
        const val REASON_EXIT_SELF = 1
        const val REASON_SIGNALED = 2
        const val REASON_LOW_MEMORY = 3
        const val REASON_CRASH = 4
        const val REASON_CRASH_NATIVE = 5
        const val REASON_ANR = 6
        const val REASON_INITIALIZATION_FAILURE = 7
        const val REASON_PERMISSION_CHANGE = 8
        const val REASON_EXCESSIVE_RESOURCE_USAGE = 9
        const val REASON_USER_REQUESTED = 10
        const val REASON_USER_STOPPED = 11
        const val REASON_DEPENDENCY_DIED = 12
        const val REASON_OTHER = 13
        const val REASON_FREEZER = 14
        const val REASON_PACKAGE_STATE_CHANGE = 15
        const val REASON_PACKAGE_UPDATED = 16
    }
}
