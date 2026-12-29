package exact.android

import android.icu.lang.UCharacter
import android.icu.lang.UProperty
import android.os.SystemClock
import android.view.View
import android.view.accessibility.AccessibilityEvent
import exact.android.CanvasAccessibility.Companion.SCOPED_LIVE_ID_BASE
import exact.android.CanvasAccessibility.Companion.liveRegionModeOf
import exact.android.CanvasAccessibility.Companion.scopedLiveVirtualId
import exact.android.CanvasAccessibility.Companion.validateScopedLiveSnapshot

internal data class LiveText(val text: String, val trailingNewline: Boolean)

/**
 * Live-region announcement state machine shared by [CanvasAccessibility] and JVM tests.
 *
 * Seeds initial live content silently unless immediate announcements are enabled (for example, a
 * newly presented modal sheet), tracks logical live-region text independently of partial viewport
 * clipping, retains baselines across temporary scroll/modal occlusion, and commits announcement
 * state only when the host accepts the event.
 */
internal class LiveRegionTracker(
    baselineInitialized: Boolean = false,
) {
    private class Entry(
        var generation: Int,
        var lastObservedText: String,
        var lastAnnouncedText: String,
        var lastAnnouncedMs: Long,
        var pendingText: String?,
        var pendingTrailingNewline: Boolean,
        var mode: Int,
        var exposed: Boolean,
        var retryAtMs: Long = 0L,
    )

    private val entries = HashMap<Int, Entry>(4)
    private val pendingIds = HashSet<Int>(4)
    internal var lastInspectedCount: Int = 0
        private set
    var baselineInitialized: Boolean = baselineInitialized
        private set

    fun hasPending(): Boolean = pendingIds.isNotEmpty()

    private fun setPending(id: Int, entry: Entry, text: String, trailingNewline: Boolean) {
        entry.pendingText = text
        entry.pendingTrailingNewline = trailingNewline
        pendingIds.add(id)
    }

    private fun clearPending(id: Int, entry: Entry) {
        entry.pendingText = null
        entry.pendingTrailingNewline = false
        entry.retryAtMs = 0L
        pendingIds.remove(id)
    }

    fun enableImmediateAnnouncements() {
        baselineInitialized = true
    }

    /**
     * Prune explicitly removed, hidden (`aria-hidden`/`opacity <= 0`/`inert`), or `aria-live="off"`
     * entries while announcement delivery is suspended (for example, behind a modal dialog) without
     * altering baselines for temporarily occluded regions.
     */
    fun pruneInactiveLiveRegions(scene: SceneState) {
        if (!baselineInitialized || entries.isEmpty()) return
        val it = entries.entries.iterator()
        while (it.hasNext()) {
            val (id, entry) = it.next()
            val node = scene.nodes[id]
            val mode = if (node != null) liveRegionModeOf(node) else View.ACCESSIBILITY_LIVE_REGION_NONE
            if (node == null || node.generation != entry.generation ||
                mode == View.ACCESSIBILITY_LIVE_REGION_NONE ||
                isExplicitlyHiddenFromAx(scene, node)
            ) {
                pendingIds.remove(id)
                it.remove()
            } else {
                entry.exposed = false
                clearPending(id, entry)
                entry.mode = mode
            }
        }
    }

    fun reconcile(
        scene: SceneState,
        exposedOrder: List<Int>,
        exposedSet: Set<Int>,
        nowMs: Long,
        renderRootOverride: Int = 0,
        affectedIds: Set<Int>? = null,
        readingRank: Map<Int, Int>? = null,
        transformFor: ((Int) -> GestureController.TransformState?)? = null,
        emit: (id: Int, text: String) -> Boolean,
    ): Long {
        if (!baselineInitialized) {
            entries.clear()
            pendingIds.clear()
            for (id in scene.liveRegionIds) {
                val node = scene.nodes[id] ?: continue
                val mode = liveRegionModeOf(node)
                if (mode == View.ACCESSIBILITY_LIVE_REGION_NONE) continue
                if (!belongsToSurface(scene, node, renderRootOverride)) continue
                if (isExplicitlyHiddenFromAx(scene, node)) continue
                val exposed = exposedSet.contains(id)
                val liveText = collectLiveRegionTextWithBoundary(scene, node, transformFor)
                entries[id] = Entry(
                    node.generation,
                    liveText.text,
                    liveText.text,
                    nowMs,
                    null,
                    false,
                    mode,
                    exposed = exposed,
                )
            }
            baselineInitialized = true
            return Long.MAX_VALUE
        }

        if (affectedIds == null && entries.isNotEmpty()) {
            val it = entries.entries.iterator()
            while (it.hasNext()) {
                val (id, entry) = it.next()
                val node = scene.nodes[id]
                val mode = if (node != null) liveRegionModeOf(node) else View.ACCESSIBILITY_LIVE_REGION_NONE
                if (node == null || node.generation != entry.generation ||
                    mode == View.ACCESSIBILITY_LIVE_REGION_NONE ||
                    isExplicitlyHiddenFromAx(scene, node)
                ) {
                    pendingIds.remove(id)
                    it.remove()
                } else if (!exposedSet.contains(id)) {
                    entry.exposed = false
                    clearPending(id, entry)
                    entry.mode = mode
                }
            }
        }

        var earliestDueMs = Long.MAX_VALUE
        var inspected = 0
        val candidates: Iterable<Int> = when {
            affectedIds == null -> exposedOrder
            affectedIds.size <= 1 -> affectedIds
            readingRank != null -> affectedIds.sortedBy { readingRank[it] ?: Int.MAX_VALUE }
            else -> exposedOrder.filter { affectedIds.contains(it) }
        }
        for (id in candidates) {
            inspected++
            if (affectedIds != null && !exposedSet.contains(id)) continue
            if (!scene.liveRegionIds.contains(id)) continue
            val node = scene.nodes[id] ?: continue
            val mode = liveRegionModeOf(node)
            if (mode == View.ACCESSIBILITY_LIVE_REGION_NONE) continue
            // Diff against logical live-region text so partial viewport clipping during scrolling
            // never invents text changes across multi-child containers.
            val liveText = collectLiveRegionTextWithBoundary(scene, node, transformFor)
            val text = liveText.text
            val prev = entries[id]
            val isNew = prev == null || prev.generation != node.generation
            val wasOccluded = prev != null && !prev.exposed
            if (text.isEmpty()) {
                if (isNew) {
                    pendingIds.remove(id)
                    entries[id] = Entry(node.generation, "", "", nowMs, null, false, mode, exposed = true)
                } else {
                    prev.lastObservedText = ""
                    prev.lastAnnouncedText = ""
                    clearPending(id, prev)
                    prev.mode = mode
                    prev.exposed = true
                }
                continue
            }
            val entry = if (isNew) {
                pendingIds.remove(id)
                Entry(node.generation, text, "", nowMs, null, false, mode, exposed = true).also {
                    entries[id] = it
                }
            } else {
                prev.also {
                    it.exposed = true
                    it.mode = mode
                }
            }
            val textChanged = isNew || entry.lastObservedText != text
            entry.lastObservedText = text
            if (!isNew && entry.lastAnnouncedText == text) {
                clearPending(id, entry)
            } else if (textChanged || wasOccluded || entry.pendingText != null) {
                if (textChanged && mode == View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE && entry.retryAtMs > 0L) {
                    entry.retryAtMs = 0L
                }
                if (entry.retryAtMs > 0L && nowMs < entry.retryAtMs) {
                    setPending(id, entry, text, liveText.trailingNewline)
                    if (entry.retryAtMs < earliestDueMs) earliestDueMs = entry.retryAtMs
                } else if (shouldAnnounceLiveUpdate(
                        mode = mode,
                        prevAnnouncedText = entry.lastAnnouncedText.ifEmpty { null },
                        prevAnnouncedMs = entry.lastAnnouncedMs,
                        nextText = text,
                        nowMs = nowMs,
                        revealed = isNew,
                        settled = false,
                        trailingNewline = liveText.trailingNewline,
                    )
                ) {
                    if (emit(id, text)) {
                        entry.lastAnnouncedText = text
                        entry.lastAnnouncedMs = nowMs
                        clearPending(id, entry)
                    } else {
                        setPending(id, entry, text, liveText.trailingNewline)
                        val retryDue = nowMs + LIVE_CADENCE_MS
                        entry.retryAtMs = retryDue
                        if (retryDue < earliestDueMs) earliestDueMs = retryDue
                    }
                } else {
                    setPending(id, entry, text, liveText.trailingNewline)
                    val due = entry.lastAnnouncedMs + LIVE_CADENCE_MS
                    if (due < earliestDueMs) earliestDueMs = due
                }
            }
        }
        if (affectedIds != null && pendingIds.isNotEmpty()) {
            for (pid in pendingIds) {
                inspected++
                val entry = entries[pid] ?: continue
                if (entry.pendingText != null) {
                    val due = if (entry.retryAtMs > 0L) entry.retryAtMs else entry.lastAnnouncedMs + LIVE_CADENCE_MS
                    if (due < earliestDueMs) earliestDueMs = due
                }
            }
        }
        lastInspectedCount = inspected
        return earliestDueMs
    }

    fun flush(
        scene: SceneState,
        exposedOrder: List<Int>,
        exposedSet: Set<Int>,
        nowMs: Long,
        readingRank: Map<Int, Int>? = null,
        transformFor: ((Int) -> GestureController.TransformState?)? = null,
        emit: (id: Int, text: String) -> Boolean,
    ): Long {
        lastInspectedCount = 0
        if (!baselineInitialized || pendingIds.isEmpty()) return Long.MAX_VALUE
        val candidates: List<Int> = when {
            pendingIds.size == 1 -> listOf(pendingIds.first())
            readingRank != null -> pendingIds.sortedBy { readingRank[it] ?: Int.MAX_VALUE }
            else -> {
                val ordered = ArrayList<Int>(pendingIds.size)
                for (id in exposedOrder) {
                    if (pendingIds.contains(id)) ordered.add(id)
                }
                for (id in pendingIds) {
                    if (!exposedSet.contains(id)) ordered.add(id)
                }
                ordered
            }
        }
        var earliestDueMs = Long.MAX_VALUE
        var inspected = 0
        for (id in candidates) {
            inspected++
            val entry = entries[id]
            if (entry == null) {
                pendingIds.remove(id)
                continue
            }
            val node = scene.nodes[id]
            val mode = if (node != null) liveRegionModeOf(node) else View.ACCESSIBILITY_LIVE_REGION_NONE
            if (node == null || node.generation != entry.generation ||
                mode == View.ACCESSIBILITY_LIVE_REGION_NONE ||
                isExplicitlyHiddenFromAx(scene, node)
            ) {
                pendingIds.remove(id)
                entries.remove(id)
                continue
            }
            if (!exposedSet.contains(id)) {
                entry.exposed = false
                clearPending(id, entry)
                entry.mode = mode
                continue
            }
            val pending = entry.pendingText
            if (pending == null) {
                pendingIds.remove(id)
                continue
            }
            entry.mode = mode
            val liveText = collectLiveRegionTextWithBoundary(scene, node, transformFor)
            val currentText = liveText.text
            if (currentText.isEmpty()) {
                entry.lastObservedText = ""
                entry.lastAnnouncedText = ""
                clearPending(id, entry)
                continue
            }
            val text = if (currentText != entry.lastObservedText) currentText else pending
            val due = if (entry.retryAtMs > 0L) entry.retryAtMs else entry.lastAnnouncedMs + LIVE_CADENCE_MS
            if ((entry.retryAtMs == 0L && mode == View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE) || nowMs >= due) {
                if (shouldAnnounceLiveUpdate(
                        mode = mode,
                        prevAnnouncedText = entry.lastAnnouncedText.ifEmpty { null },
                        prevAnnouncedMs = entry.lastAnnouncedMs,
                        nextText = text,
                        nowMs = nowMs,
                        revealed = false,
                        settled = true,
                        trailingNewline = liveText.trailingNewline || entry.pendingTrailingNewline,
                    )
                ) {
                    if (emit(id, text)) {
                        entry.lastObservedText = text
                        entry.lastAnnouncedText = text
                        entry.lastAnnouncedMs = nowMs
                        clearPending(id, entry)
                    } else if (entry.retryAtMs == 0L) {
                        // First trailing attempt failed: allow one bounded retry after LIVE_CADENCE_MS.
                        val retryDue = nowMs + LIVE_CADENCE_MS
                        entry.retryAtMs = retryDue
                        setPending(id, entry, text, liveText.trailingNewline || entry.pendingTrailingNewline)
                        if (retryDue < earliestDueMs) earliestDueMs = retryDue
                    } else {
                        // Stop retrying on a timer loop; future deltas touching this region retry.
                        entry.lastObservedText = entry.lastAnnouncedText
                        clearPending(id, entry)
                    }
                } else {
                    entry.lastObservedText = text
                    clearPending(id, entry)
                }
            } else if (due < earliestDueMs) {
                earliestDueMs = due
            }
        }
        lastInspectedCount = inspected
        return earliestDueMs
    }

    companion object {
        // Matches `apple/accessibility/Accessibility.swift` (`shouldAnnounceLiveText`, 0.35s).
        const val LIVE_CADENCE_MS = 350L

        fun belongsToSurface(scene: SceneState, node: SceneNode, renderRootOverride: Int): Boolean {
            var cur: SceneNode? = node
            var depth = 0
            val maxSteps = scene.nodes.size
            while (cur != null) {
                if (renderRootOverride != 0) {
                    if (cur.id == renderRootOverride) return true
                    if (cur.isDialogRoot) return false
                } else if (cur.isDialogRoot) {
                    return false
                }
                val pid = cur.parentId
                if (pid == 0) {
                    if (renderRootOverride != 0) return false
                    for (r in scene.roots) {
                        if (r == cur.id) return true
                    }
                    return false
                }
                if (pid == cur.id || depth >= maxSteps) return false
                cur = scene.nodes[pid]
                depth++
            }
            return false
        }

        fun hasNestedLiveBoundary(
            scene: SceneState,
            node: SceneNode,
            transformFor: ((Int) -> GestureController.TransformState?)? = null,
        ): Boolean {
            if (node.children.isEmpty()) return false
            val maxSteps = scene.nodes.size.coerceAtLeast(1)
            val stack = ArrayList<SceneNode>(8)
            val rootKids = if (PAINT_ORDER) node.readingChildren else node.children
            for (i in rootKids.size - 1 downTo 0) {
                val child = scene.nodes[rootKids[i]] ?: continue
                if (!child.inert && !child.isCovered && !child.isAxHidden && !child.isDialogRoot &&
                    child.foundOpacity(transformFor?.invoke(child.id)) > 0f
                ) {
                    stack.add(child)
                }
            }
            var steps = 0
            while (stack.isNotEmpty() && steps < maxSteps) {
                val cur = stack.removeAt(stack.size - 1)
                steps++
                if (cur.isAxLive || cur.isAxLiveOff) return true
                val kids = if (PAINT_ORDER) cur.readingChildren else cur.children
                for (i in kids.size - 1 downTo 0) {
                    val child = scene.nodes[kids[i]] ?: continue
                    if (!child.inert && !child.isCovered && !child.isAxHidden && !child.isDialogRoot &&
                        child.foundOpacity(transformFor?.invoke(child.id)) > 0f
                    ) {
                        stack.add(child)
                    }
                }
            }
            return false
        }

        /**
         * True when `node` is explicitly hidden from accessibility (`aria-hidden`, `opacity <= 0`,
         * or effective authored `inert`), distinct from temporary route-cover occlusion
         * (`isCovered`). Walks full logical ancestry past `renderRootOverride` so an `aria-hidden`
         * ancestor above a dialog or sheet still suppresses announcements.
         */
        fun isExplicitlyHiddenFromAx(scene: SceneState, node: SceneNode): Boolean {
            if (!node.isCovered && node.inert) return true
            return scene.isEffectivelyAxHidden(node.id)
        }

        fun liveRegionModeOf(node: SceneNode): Int = when {
            node.isAxLiveOff -> View.ACCESSIBILITY_LIVE_REGION_NONE
            node.isAxLiveAssertive -> View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE
            node.isAxLivePolite -> View.ACCESSIBILITY_LIVE_REGION_POLITE
            node.role == ROLE_ALERT -> View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE
            node.role == ROLE_STATUS || node.role == ROLE_LOG -> View.ACCESSIBILITY_LIVE_REGION_POLITE
            else -> View.ACCESSIBILITY_LIVE_REGION_NONE
        }

        fun hasTrailingNewline(raw: String): Boolean {
            for (i in raw.length - 1 downTo 0) {
                val c = raw[i]
                if (c == '\n' || c == '\r') return true
                if (!c.isWhitespace()) return false
            }
            return false
        }

        /**
         * Decides whether a live-region text update announces immediately or waits for the trailing
         * [LIVE_CADENCE_MS] flush (`LiveRegionTracker`). Assertive regions, newly mounted or
         * revealed regions, settled flushes, finished sentences and updates past [LIVE_CADENCE_MS]
         * announce immediately; rapid mid-sentence polite updates wait. A sentence is finished by a
         * trailing newline or a character with Unicode's `Sentence_Terminal` property, as in
         * `apple/accessibility/Accessibility.swift` `shouldAnnounceLiveText`.
         */
        fun shouldAnnounceLiveUpdate(
            mode: Int,
            prevAnnouncedText: String?,
            prevAnnouncedMs: Long,
            nextText: String,
            nowMs: Long,
            revealed: Boolean,
            settled: Boolean,
            trailingNewline: Boolean = false,
        ): Boolean {
            if (mode == View.ACCESSIBILITY_LIVE_REGION_NONE || nextText.isEmpty()) return false
            if (!revealed && prevAnnouncedText == nextText) return false
            if (mode == View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE || revealed || settled || prevAnnouncedText == null) {
                return true
            }
            val last = nextText.codePointBefore(nextText.length)
            return trailingNewline || last == '\n'.code ||
                (nowMs - prevAnnouncedMs) >= LIVE_CADENCE_MS ||
                UCharacter.hasBinaryProperty(last, UProperty.S_TERM)
        }

        fun collectLiveRegionTextWithBoundary(
            scene: SceneState,
            node: SceneNode,
            transformFor: ((Int) -> GestureController.TransformState?)? = null,
        ): LiveText {
            val raw = if (node.kind == KIND_TEXT && node.children.isEmpty()) {
                node.text.ifEmpty { node.label }
            } else {
                val sb = StringBuilder()
                scene.descendantText(node, sb, skipNestedLive = true, transformFor = transformFor)
                if (sb.isNotEmpty()) sb.toString() else node.label
            }
            val trimmed = raw.trim()
            return LiveText(trimmed, trimmed.isNotEmpty() && hasTrailingNewline(raw))
        }

        fun collectLiveRegionText(
            scene: SceneState,
            node: SceneNode,
            transformFor: ((Int) -> GestureController.TransformState?)? = null,
        ): String = collectLiveRegionTextWithBoundary(scene, node, transformFor).text
    }
}

internal fun CanvasAccessibility.cancelLiveFlush() {
    if (liveFlushPosted) {
        liveFlushPosted = false
        view.removeCallbacks(liveFlushRunnable)
    }
}

private fun CanvasAccessibility.scheduleLiveFlush(delayMs: Long) {
    view.removeCallbacks(liveFlushRunnable)
    liveFlushPosted = true
    view.postDelayed(liveFlushRunnable, delayMs.coerceAtLeast(1L))
}

internal fun CanvasAccessibility.canAnnounceSurface(): Boolean {
    if (!enabled || !isRestoreSurfaceReady()) return false
    val onlyRoot = view.renderRootOverride
    return if (onlyRoot != 0) scene.nodes.containsKey(onlyRoot) else scene.roots.isNotEmpty()
}

internal fun CanvasAccessibility.collectAffectedLiveRegions(): Set<Int>? {
    if (!liveBaselineInitialized || !lastSurfaceActive || stale || scene.axTopologyChanged) return null
    if (scene.liveRegionIds.isEmpty()) return if (liveTracker != null) null else emptySet()
    var affected: HashSet<Int>? = null
    val maxSteps = scene.nodes.size
    for (id in scene.axTouchedIds) {
        var cur = id
        var depth = 0
        while (cur != 0 && depth < maxSteps) {
            if (scene.liveRegionIds.contains(cur)) {
                (affected ?: HashSet<Int>(4).also { affected = it }).add(cur)
            }
            val pid = scene.nodes[cur]?.parentId ?: break
            if (pid == cur) break
            cur = pid
            depth++
        }
    }
    return affected ?: emptySet()
}

internal fun CanvasAccessibility.pruneScopedLiveSnapshots(affectedIds: Set<Int>? = null) {
    val snaps = scopedLiveSnapshots ?: return
    if (snaps.isEmpty()) return
    if (affectedIds != null) {
        for (origId in affectedIds) {
            val sid = scopedLiveVirtualId(origId)
            val snap = snaps[sid] ?: continue
            if (!absRects.containsKey(origId) ||
                !validateScopedLiveSnapshot(scene, origId, snap.generation, snap.text, gestures::transformFor)
            ) {
                snaps.remove(sid)
            }
        }
        return
    }
    val it = snaps.entries.iterator()
    while (it.hasNext()) {
        val (sid, snap) = it.next()
        val origId = SCOPED_LIVE_ID_BASE - sid
        if (!absRects.containsKey(origId) ||
            !validateScopedLiveSnapshot(scene, origId, snap.generation, snap.text, gestures::transformFor)
        ) {
            it.remove()
        }
    }
}

private fun CanvasAccessibility.rescheduleLiveFlush(earliestDueMs: Long, nowMs: Long) {
    if (earliestDueMs < Long.MAX_VALUE) {
        scheduleLiveFlush(earliestDueMs - nowMs)
    } else {
        cancelLiveFlush()
    }
}

internal fun CanvasAccessibility.reconcileLiveRegions(force: Boolean, precomputedAffected: Set<Int>? = null) {
    if (!enabled) {
        if (liveTracker != null || liveFlushPosted || scopedLiveSnapshots?.isNotEmpty() == true ||
            liveBaselineInitialized != immediateInitialAnnouncements
        ) {
            resetLiveTracking()
        }
        return
    }
    if (!canAnnounceSurface()) {
        lastSurfaceActive = false
        cancelQueuedAnnouncements()
        liveTracker?.pruneInactiveLiveRegions(scene)
        return
    }
    if (scene.liveRegionIds.isEmpty()) {
        if (liveTracker != null || liveFlushPosted || scopedLiveSnapshots?.isNotEmpty() == true) {
            cancelLiveFlush()
            liveTracker = null
            scopedLiveSnapshots?.clear()
        }
        liveBaselineInitialized = true
        immediateInitialAnnouncements = false
        lastSurfaceActive = true
        return
    }
    val affected = when {
        force -> null
        precomputedAffected != null -> precomputedAffected
        else -> collectAffectedLiveRegions()
    }
    if (affected != null && affected.isEmpty()) {
        return
    }
    val wasInitialized = liveBaselineInitialized
    // Ensure absRects reflects the current scene without triggering nested baseline seeding.
    liveBaselineInitialized = true
    refresh()
    lastSurfaceActive = true
    val tracker = liveTracker ?: LiveRegionTracker(baselineInitialized = wasInitialized).also {
        liveTracker = it
    }
    val nowMs = SystemClock.uptimeMillis()
    val earliestDue = tracker.reconcile(
        scene = scene,
        exposedOrder = exposedLiveIds ?: emptyList(),
        exposedSet = absRects.keys,
        nowMs = nowMs,
        renderRootOverride = view.renderRootOverride,
        affectedIds = affected,
        readingRank = liveReadingRank,
        transformFor = gestures::transformFor,
        emit = this::emitLiveRegionEvent,
    )
    liveBaselineInitialized = tracker.baselineInitialized
    if (liveBaselineInitialized) immediateInitialAnnouncements = false
    rescheduleLiveFlush(earliestDue, nowMs)
}

internal fun CanvasAccessibility.flushPendingLiveRegions() {
    liveFlushPosted = false
    if (!enabled) {
        resetLiveTracking()
        return
    }
    if (!canAnnounceSurface()) {
        lastSurfaceActive = false
        return
    }
    val tracker = liveTracker ?: return
    refresh()
    val nowMs = SystemClock.uptimeMillis()
    val earliestDue = tracker.flush(
        scene,
        exposedLiveIds ?: emptyList(),
        absRects.keys,
        nowMs,
        readingRank = liveReadingRank,
        transformFor = gestures::transformFor,
        emit = this::emitLiveRegionEvent,
    )
    if (scene.liveRegionIds.isEmpty() && !tracker.hasPending()) {
        liveTracker = null
        scopedLiveSnapshots?.clear()
    }
    rescheduleLiveFlush(earliestDue, nowMs)
}

private fun CanvasAccessibility.emitLiveRegionEvent(id: Int, text: String): Boolean {
    val node = scene.nodes[id] ?: return false
    val words = if (TEXT_LANGUAGE) scene.spokenLiveText(node, text, gestures::transformFor) else text
    if (LiveRegionTracker.hasNestedLiveBoundary(scene, node, gestures::transformFor)) {
        if (!absRects.containsKey(id)) return false
        val mode = liveRegionModeOf(node)
        if (mode == View.ACCESSIBILITY_LIVE_REGION_NONE) return false
        val scopedId = scopedLiveVirtualId(id)
        val snaps = scopedLiveSnapshots ?: HashMap<Int, CanvasAccessibility.ScopedLiveSnapshot>(4).also {
            scopedLiveSnapshots = it
        }
        val prevSnap = snaps[scopedId]
        snaps[scopedId] = CanvasAccessibility.ScopedLiveSnapshot(node.generation, text)
        val sent = sendVirtual(scopedId, AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED) { event ->
            event.contentChangeTypes = AccessibilityEvent.CONTENT_CHANGE_TYPE_TEXT
            event.text.add(words)
        }
        if (!sent) {
            if (prevSnap != null) {
                snaps[scopedId] = prevSnap
            } else {
                snaps.remove(scopedId)
            }
        }
        return sent
    }
    return sendVirtual(id, AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED) { event ->
        event.contentChangeTypes = if (node.kind == KIND_TEXT || childIds[id].isNullOrEmpty()) {
            AccessibilityEvent.CONTENT_CHANGE_TYPE_TEXT
        } else {
            AccessibilityEvent.CONTENT_CHANGE_TYPE_SUBTREE
        }
        event.text.add(words)
    }
}
