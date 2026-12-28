package exact.modules.exact_background

import android.content.SharedPreferences
import exact.modules.exact_background.ExactBackgroundCoordinator.PromotedSuccessor

internal fun ExactBackgroundCoordinator.isOwnerAndTokenCurrentLocked(
    taskId: String,
    accountId: String,
    expectedEpoch: Long,
    expectedToken: Long,
    isOneShot: Boolean,
    workId: String = "",
): Boolean {
    if (!isEpochCurrentLocked(accountId, expectedEpoch)) return false
    if (expectedToken > 0L) {
        if (owners.getLong(tokenKey(taskId), -1L) != expectedToken) return false
    } else if (owners.contains(tokenKey(taskId))) {
        return false
    }
    val persistedOwner = if (isOneShot) {
        owners.getString(oneShotAccountKey(taskId), null)
    } else {
        owners.getString(accountKey(taskId), null)
    }
    if (persistedOwner != accountId) return false
    if (isOneShot && owners.contains(oneShotEpochKey(taskId))) {
        if (owners.getLong(oneShotEpochKey(taskId), -1L) != expectedEpoch) return false
    }
    if (isOneShot && workId.isNotEmpty()) {
        val expectedWorkId = owners.getString(oneShotWorkIdKey(taskId), null)
        if (expectedWorkId != null && workId != expectedWorkId) return false
    }
    return true
}

internal fun ExactBackgroundCoordinator.isWorkerAuthorizedLocked(
    taskId: String,
    accountId: String,
    expectedEpoch: Long,
    expectedToken: Long,
    isOneShot: Boolean,
    expectedNetwork: ExactBackgroundNetworkMode?,
    expectedCharging: Boolean?,
    workId: String = "",
): Boolean {
    if (strictDeclarations) {
        val decl = declaredTasks[taskId] ?: return false
        if (expectedToken <= 0L) return false
        if (expectedNetwork == null || expectedNetwork != decl.network) return false
        if (expectedCharging == null || expectedCharging != decl.charging) return false
    }
    return isOwnerAndTokenCurrentLocked(
        taskId, accountId, expectedEpoch, expectedToken, isOneShot, workId,
    )
}

internal fun ExactBackgroundCoordinator.retireUndeclaredTaskLocked(taskId: String) {
    val nextToken = owners.getLong(tokenKey(taskId), 0L) + 1L
    val editor = owners.edit()
        .putLong(tokenKey(taskId), nextToken)
        .putString(pendingCancelPeriodicKey(taskId), "*")
    removePeriodicKeys(editor, taskId)
    removeOneShotKeys(editor, taskId)
    removeSuccessorKeys(editor, taskId)
    ExactBackgroundPrefs.removeTakeoverKeys(editor, taskId)
    if (editor.commitPreservingInterrupt()) pendingRestores.remove(taskId)
    clearRetryAndCleanupStateLocked(taskId)
    runCatching {
        scheduler.cancelUniqueWork(ExactBackgroundSession.uniquePeriodicWorkName(taskId))
        owners.edit().remove(pendingCancelPeriodicKey(taskId)).commitPreservingInterrupt()
    }
    runCatching { scheduler.cancelUniqueWork(ExactBackgroundSession.uniqueOneShotWorkName(taskId)) }
}

internal fun ExactBackgroundCoordinator.rebindUpgradedTaskLocked(
    taskId: String,
    accountId: String,
    epoch: Long,
    isOneShot: Boolean,
    decl: ExactBackgroundTaskSpec,
): Boolean = ExactBackgroundPrefs.rebindUpgradedTask(
    owners, scheduler, clockMs, pendingRestores, taskId, accountId, epoch, isOneShot, decl,
)

internal fun ExactBackgroundCoordinator.reconcileStrictDeclarationsLocked() {
    val periodicPrefix = accountKey("")
    val oneShotPrefix = oneShotAccountKey("")
    val seenIds = LinkedHashSet<String>()
    for (key in owners.all.keys) {
        if (key.startsWith(periodicPrefix)) seenIds += key.removePrefix(periodicPrefix)
        if (key.startsWith(oneShotPrefix)) seenIds += key.removePrefix(oneShotPrefix)
    }
    for (taskId in seenIds.sorted()) {
        if (taskId in activeAttempts || taskId in pendingRestores) continue
        if (owners.getBoolean(pendingTakeoverKey(taskId), false)) continue
        val decl = declaredTasks[taskId]
        if (decl == null) {
            retireUndeclaredTaskLocked(taskId)
            continue
        }
        val periodicAccount = owners.getString(accountKey(taskId), null)
        val periodicSpec = owners.getString(specKey(taskId), null)
        if (periodicAccount != null && periodicSpec != null) {
            val parts = periodicSpec.split(":")
            val epoch = parts.getOrNull(0)?.toLongOrNull()
            if (epoch != null && isEpochCurrentLocked(periodicAccount, epoch) &&
                (parts.getOrNull(2) != decl.network.wire ||
                    parts.getOrNull(3) != decl.charging.toString() ||
                    owners.getBoolean(pendingConfirmKey(taskId), false))
            ) {
                rebindUpgradedTaskLocked(taskId, periodicAccount, epoch, isOneShot = false, decl = decl)
                if (taskId in pendingRestores) continue
            }
        }
        val osAccount = owners.getString(oneShotAccountKey(taskId), null)
        val osEpoch = owners.getLong(oneShotEpochKey(taskId), -1L)
        if (osAccount != null &&
            !owners.getBoolean(pendingOneShotKey(taskId), false) &&
            isEpochCurrentLocked(osAccount, osEpoch)
        ) {
            val storedNet = owners.getString(oneShotNetworkKey(taskId), null)
            val storedChg = owners.getBoolean(oneShotChargingKey(taskId), false)
            if (storedNet != decl.network.wire || storedChg != decl.charging) {
                if (!pruneTerminalOneShotRowLocked(taskId)) continue
                if (owners.getString(oneShotAccountKey(taskId), null) == osAccount) {
                    rebindUpgradedTaskLocked(taskId, osAccount, osEpoch, isOneShot = true, decl = decl)
                }
            }
        }
    }
}

internal fun ExactBackgroundCoordinator.reconcilePendingOneShotLocked(taskId: String) {
    val accountId = owners.getString(oneShotAccountKey(taskId), null)
    val token = if (accountId != null) nextTokenLocked(taskId, preserveForAccount = accountId) else 1L
    ExactBackgroundPrefs.reconcilePendingOneShot(
        owners, scheduler, clockMs, pendingRestores, declaredTasks, strictDeclarations, taskId, token,
        ::isEpochCurrentLocked,
    )
}

internal fun ExactBackgroundCoordinator.pruneStaleSuccessorLocked(taskId: String) {
    if (!owners.getBoolean(successorFlagKey(taskId), false)) return
    if (strictDeclarations && taskId !in declaredTasks) {
        clearSuccessorLocked(taskId)
        return
    }
    val succAccount = owners.getString(successorAccountKey(taskId), null)
    val succEpoch = owners.getLong(successorEpochKey(taskId), -1L)
    if (succAccount == null || !isEpochCurrentLocked(succAccount, succEpoch)) {
        clearSuccessorLocked(taskId)
    }
}

internal fun ExactBackgroundCoordinator.readPromotableSuccessorLocked(taskId: String): PromotedSuccessor? {
    if (taskId in pendingOneShotCleanups ||
        isRetryingOneShotLocked(taskId) ||
        owners.getBoolean(pendingTakeoverKey(taskId), false)
    ) {
        return null
    }
    if (!owners.getBoolean(successorFlagKey(taskId), false)) return null
    if (strictDeclarations && taskId !in declaredTasks) {
        clearSuccessorLocked(taskId)
        return null
    }
    val succAccount = owners.getString(successorAccountKey(taskId), null)
    val succEpoch = owners.getLong(successorEpochKey(taskId), -1L)
    val succDue = owners.getLong(successorDueKey(taskId), 0L)
    val succNetWire = owners.getString(successorNetworkKey(taskId), "connected") ?: "connected"
    val declared = declaredTasks[taskId]
    val succNet = declared?.network
        ?: ExactBackgroundNetworkMode.values().firstOrNull { it.wire == succNetWire }
        ?: ExactBackgroundNetworkMode.CONNECTED
    val succCharging = declared?.charging
        ?: owners.getBoolean(successorChargingKey(taskId), false)
    if (succAccount == null || !isEpochCurrentLocked(succAccount, succEpoch)) {
        clearSuccessorLocked(taskId)
        return null
    }
    if (!pruneTerminalOneShotRowLocked(taskId)) return null
    val token = nextTokenLocked(taskId, preserveForAccount = succAccount)
    val existingAccount = owners.getString(oneShotAccountKey(taskId), null)
    val existingEpoch = if (owners.contains(oneShotEpochKey(taskId))) {
        owners.getLong(oneShotEpochKey(taskId), -1L)
    } else {
        succEpoch
    }
    val sameExistingOneShot = existingAccount == succAccount &&
        existingEpoch == succEpoch &&
        owners.contains(oneShotDueKey(taskId))
    val existingDue = if (sameExistingOneShot) owners.getLong(oneShotDueKey(taskId), succDue) else succDue
    if (sameExistingOneShot &&
        existingDue <= succDue &&
        !owners.getBoolean(pendingOneShotKey(taskId), false) &&
        owners.getString(oneShotNetworkKey(taskId), null) == succNet.wire &&
        owners.getBoolean(oneShotChargingKey(taskId), false) == succCharging &&
        owners.getString(oneShotWorkIdKey(taskId), null) != null
    ) {
        ExactBackgroundPrefs.consumeCoveredSuccessor(
            owners, pendingRestores, declaredTasks, taskId, succAccount, succEpoch,
            existingDue, succNet.wire, succCharging,
        )
        return null
    }
    val effectiveDue = if (sameExistingOneShot) minOf(existingDue, succDue) else succDue
    val delayMs = (effectiveDue - clockMs()).coerceAtLeast(0L)
    val work = ExactOutboxWakeWorker.buildOneShotWork(
        taskId = taskId,
        accountId = succAccount,
        accountEpoch = succEpoch,
        registrationToken = token,
        minDelayMs = delayMs,
        network = succNet,
        charging = succCharging,
    )
    return PromotedSuccessor(succAccount, succEpoch, token, effectiveDue, succNet, succCharging, work)
}

internal fun ExactBackgroundCoordinator.removePeriodicKeys(editor: SharedPreferences.Editor, taskId: String) =
    ExactBackgroundPrefs.removePeriodicKeys(editor, taskId)

internal fun ExactBackgroundCoordinator.removeOneShotKeys(editor: SharedPreferences.Editor, taskId: String) =
    ExactBackgroundPrefs.removeOneShotKeys(editor, taskId)

internal fun ExactBackgroundCoordinator.removeSuccessorKeys(editor: SharedPreferences.Editor, taskId: String) =
    ExactBackgroundPrefs.removeSuccessorKeys(editor, taskId)

private fun ExactBackgroundCoordinator.clearSuccessorLocked(taskId: String) {
    owners.edit().also { removeSuccessorKeys(it, taskId) }.commitPreservingInterrupt()
}
