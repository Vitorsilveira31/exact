package android.os

object Process {
    const val THREAD_PRIORITY_URGENT_AUDIO = -19
    fun setThreadPriority(priority: Int) = check(priority == THREAD_PRIORITY_URGENT_AUDIO)
}
