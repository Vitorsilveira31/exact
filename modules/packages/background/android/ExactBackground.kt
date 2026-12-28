package exact.modules.exact_background

import android.content.Context
import androidx.work.ExistingPeriodicWorkPolicy
import androidx.work.ExistingWorkPolicy
import androidx.work.OneTimeWorkRequest
import androidx.work.Operation
import androidx.work.PeriodicWorkRequest
import androidx.work.WorkManager
import exact.runtime.CallContext
import java.util.concurrent.locks.ReentrantReadWriteLock
import kotlin.concurrent.read
import kotlin.concurrent.write

/**
 * WorkManager operations performed by the app-owned coordinator. Each waits until
 * WorkManager applies the change and throws on failure so durable metadata stays consistent.
 */
interface ExactWorkScheduler {
    fun enqueueUniquePeriodicWork(
        name: String,
        policy: ExistingPeriodicWorkPolicy,
        work: PeriodicWorkRequest,
    )

    fun enqueueUniqueOneTimeWork(
        name: String,
        policy: ExistingWorkPolicy,
        work: OneTimeWorkRequest,
    )

    fun cancelUniqueWork(name: String)
    fun cancelAllWorkByTag(tag: String)

    /**
     * Returns `true` if `workId` is currently unfinished under `name`, `false` if confirmed
     * absent/finished, or `null` if WorkManager lookup is unavailable.
     */
    fun isWorkInstalled(name: String, workId: String): Boolean? = null
}

/**
 * Waits for [operation] through thread interrupts so an interrupt cannot misreport an applied
 * WorkManager mutation as failed; restores the interrupt flag before returning.
 */
fun awaitResult(operation: Operation) {
    var interrupted = false
    try {
        while (true) {
            try {
                operation.result.get()
                return
            } catch (_: InterruptedException) {
                interrupted = true
            }
        }
    } finally {
        if (interrupted) Thread.currentThread().interrupt()
    }
}

/** [ExactWorkScheduler] backed by Android `WorkManager`. */
class ExactWorkManagerScheduler(private val context: Context) : ExactWorkScheduler {
    private fun workManager() = WorkManager.getInstance(context)

    override fun enqueueUniquePeriodicWork(
        name: String,
        policy: ExistingPeriodicWorkPolicy,
        work: PeriodicWorkRequest,
    ) {
        awaitResult(workManager().enqueueUniquePeriodicWork(name, policy, work))
    }

    override fun enqueueUniqueOneTimeWork(
        name: String,
        policy: ExistingWorkPolicy,
        work: OneTimeWorkRequest,
    ) {
        awaitResult(workManager().enqueueUniqueWork(name, policy, work))
    }

    override fun cancelUniqueWork(name: String) {
        awaitResult(workManager().cancelUniqueWork(name))
    }

    override fun cancelAllWorkByTag(tag: String) {
        awaitResult(workManager().cancelAllWorkByTag(tag))
    }

    override fun isWorkInstalled(name: String, workId: String): Boolean? =
        try {
            workManager().getWorkInfosForUniqueWork(name).get()
                .any { !it.state.isFinished && (it.id.toString() == workId || workId in it.tags) }
        } catch (_: InterruptedException) {
            Thread.currentThread().interrupt()
            null
        } catch (_: Throwable) {
            null
        }
}

/**
 * Thin scene call-lease adapter conforming to `ExactBackgroundSyncSlice`.
 * Delegates all scheduling state to the app-owned [ExactBackgroundCoordinator].
 * Destroying a scene releases ONLY this scene handle's call lease and NEVER cancels
 * app-owned WorkManager schedules.
 */
class ExactBackgroundSession(
    private val sessionId: Long,
    private val generation: Long,
    val coordinator: ExactBackgroundCoordinator,
    private val defaultAccountId: String = "default",
) : ExactBackgroundSyncSlice {
    private val rwLock = ReentrantReadWriteLock()
    private var destroyed = false

    private fun checkLease(context: CallContext) {
        check(context.sessionId == sessionId && context.generation == generation) {
            "stale lease for background session $sessionId"
        }
    }

    private inline fun <T> withLiveLease(block: () -> T): T = rwLock.read {
        check(!destroyed) { "ExactBackgroundSession($sessionId) is destroyed" }
        block()
    }

    override suspend fun queryAvailability(
        context: CallContext,
        args: ExactBackground_QueryAvailabilityArgs,
    ): BackgroundAvailability {
        args.validate(); checkLease(context)
        return queryAvailability()
    }

    fun queryAvailability(): BackgroundAvailability = withLiveLease { coordinator.queryAvailability() }

    override suspend fun requestSync(context: CallContext, args: ExactBackground_RequestSyncArgs): Boolean {
        args.validate(); checkLease(context)
        requestSync(ExactBackgroundOneShotRequest(args.taskId, defaultAccountId, args.minDelayMs ?: 0L))
        return true
    }

    override suspend fun registerSync(context: CallContext, args: ExactBackground_RegisterSyncArgs): Boolean {
        args.validate(); checkLease(context)
        registerSync(ExactBackgroundSyncRequest(args.taskId, defaultAccountId, args.minIntervalMs))
        return true
    }

    override suspend fun unregisterSync(context: CallContext, args: ExactBackground_UnregisterSyncArgs): Boolean {
        args.validate(); checkLease(context)
        return unregisterSync(args.taskId)
    }

    fun requestSync(request: ExactBackgroundOneShotRequest) = withLiveLease { coordinator.requestSync(request) }
    fun registerSync(request: ExactBackgroundSyncRequest) = withLiveLease { coordinator.registerSync(request) }
    fun unregisterSync(taskId: String): Boolean = withLiveLease { coordinator.unregisterSync(taskId) }
    fun cancelAccountSchedules(accountId: String): Int = withLiveLease { coordinator.cancelAccountSchedules(accountId) }
    fun accountPartitionEpoch(accountId: String): Long = coordinator.accountPartitionEpoch(accountId)

    override fun destroy(sessionId: Long) {
        if (sessionId != this.sessionId) return
        destroy()
    }

    /** Releases ONLY this scene handle's call lease; app-owned WorkManager schedules survive. */
    fun destroy() {
        rwLock.write { destroyed = true }
    }

    companion object {
        const val MIN_SYNC_INTERVAL_MS: Long = 15_000L
        const val MAX_SYNC_DURATION_MS: Long = 31_536_000_000L
        const val OWNERS_PREFS = "exact.background.owners"

        fun accountTag(accountId: String): String = "exact.bg.account.$accountId"
        fun taskTag(taskId: String): String = "exact.bg.tasktag.$taskId"
        fun uniquePeriodicWorkName(taskId: String): String = "exact.bg.task.$taskId"
        fun uniqueOneShotWorkName(taskId: String): String = "exact.bg.oneshot.$taskId"
    }
}
