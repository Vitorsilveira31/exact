package exact.android

import android.animation.ValueAnimator
import android.app.AlertDialog
import android.app.Dialog
import android.content.res.ColorStateList
import android.graphics.Color
import android.graphics.drawable.ColorDrawable
import android.graphics.drawable.GradientDrawable
import android.os.Build
import android.os.SystemClock
import android.view.Gravity
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.ViewGroup
import android.view.Window
import android.view.WindowManager
import android.view.inputmethod.InputMethodManager
import android.widget.FrameLayout
import android.widget.TextView
import android.window.BackEvent
import android.window.OnBackAnimationCallback
import android.window.OnBackInvokedCallback
import android.window.OnBackInvokedDispatcher
import exact.android.images.ImageStore
import exact.android.power.WINDOW_REQUESTS
import exact.android.power.secureNewWindow
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.ceil
import kotlin.math.roundToInt

/** Only APKs with dialogs link these entry points. */
internal object DialogNative {
    @JvmStatic external fun resizeSheet(
        handle: Long, node: Int, generation: Int, width: Float, height: Float,
    ): Boolean

    @JvmStatic external fun activateDialogAction(
        handle: Long,
        revision: Long,
        actionNode: Int,
        generation: Int,
        nowMs: Long,
    ): Boolean

    @JvmStatic external fun dismissDialog(
        handle: Long,
        dialogNode: Int,
        generation: Int,
        lightDismiss: Boolean,
        nowMs: Long,
    ): Boolean
}

/** A popover leaves the surfaces below it in reach, down to a modal dialog. The page is zero. */
internal fun isUnderPopoversOnly(order: List<Int>, node: Int, isPopover: (Int) -> Boolean): Boolean =
    (node == 0 || node in order) && order.takeLastWhile { it != node }.all(isPopover)

/**
 * Alerts and action sheets use [AlertDialog] with a list when the actions exceed its
 * button slots. Sheets and popovers each have a [Dialog] with their own [ExactCanvasView]
 * and [ExactFieldHost] for the authored subtree.
 */
internal class ExactDialogHost(
    internal val activity: ExactActivity,
    private val scene: SceneState,
    private val measurer: TextMeasurer,
    private val images: ImageStore,
    private val vectors: ExactVectorRenderer,
    private val themeState: ExactThemeState,
    private val owner: OwnerGate,
    private val handleProvider: () -> Long,
    private val nowMsProvider: () -> Long,
    private val onDrainOwner: () -> Unit,
    private val onPress: (Long, Int, Int) -> Unit,
    private val onScrollReport: (ExactCanvasView, Int, Float) -> Unit,
    private val onGestureCommit: (ExactCanvasView, Long, Int, Int, Int, String) -> Unit,
    internal val onCreateSheetFieldHost: (FrameLayout, ExactCanvasView?, () -> Boolean) -> ExactFieldHost,
    private val onCreateSheetNativeViewHost: ((FrameLayout, ExactCanvasView) -> NativeViewHostSlot?)? = null,
    private val onSheetLocalScroll: () -> Unit,
    private val onCaptureHostFieldFocus: () -> ExactFieldHost.SavedFieldFocus? = { null },
    internal val hostCanvas: () -> ExactCanvasView,
    private val onRestoreHostFocus: (ExactFieldHost.SavedFieldFocus?, Long) -> Unit = { _, _ -> },
    private val onDrainOwnerAndSettle: ((() -> Unit) -> Unit)? = null,
    private val onSurfaceActivityChanged: () -> Unit = {},
) {
    internal data class AlertActionSpec(
        val node: Int,
        val generation: Int,
        val style: Int,
        val enabled: Boolean,
        val title: String,
        val testId: String,
    )

    internal data class DialogSpec(
        val node: Int,
        val generation: Int,
        val kind: Int,
        val commanded: Boolean,
        val closedby: Int,
        val presentation: Int,
        val grabber: Int = GRABBER_AUTO,
        /** The first page of a modal route's group, or zero for a dialog. [node] is then the last page. */
        val root: Int = 0,
        val title: String,
        val detents: String = "",
        val message: String,
        val actions: List<AlertActionSpec>,
    ) {
        // Outside the constructor, so that an app without anchors has no trace of it in `hashCode`.
        var place: PopoverPlace? = null
        @JvmField var backdrop: DialogBackdrop? = null
        /** The height that a route asks for, counted from one as its `detents` list them, or zero for none. */
        var stop = 0
        /** A new number asks for the same height again. */
        var request = 0
        /** The stops that the page leaves available, a bit for each of [detents], or zero for all. */
        var offered = 0
        /** One batch closed the dialog and opened it again, so it needs a new window. */
        var reopened = false
        var panelDark: Boolean? = null
        /** A stop as tall as the window reaches the top of the screen. */
        var fullSize = false
        val open get() = presentation != 0
        val popover get() = POPOVERS && presentation >= 2
        val routed get() = ROUTE_SHEETS && root != 0
        val pushed get() = routed && root != node
        fun syncSheet(state: SheetDetentState): Boolean = state.sync(detents, grabber, closedby != 0, routed, offered)
    }

    /** The box that a popover names and the button that opened it, or zeros, and its `position-area`. */
    internal class PopoverPlace(val box: Int, val button: Int, val area: Int)

    internal class PreservedRestore(
        val parentDialogId: Int,
        val fieldFocus: ExactFieldHost.SavedFieldFocus?,
        val axFocus: Long,
        val generation: Int = 0,
        val wasAlert: Boolean = false,
        val ownFieldFocus: ExactFieldHost.SavedFieldFocus? = null,
        val ownAxFocus: Long = 0L,
        val ownLiveState: CanvasAccessibility.SavedLiveTrackingState? = null,
        val ownSelectedDetent: SheetDetent? = null,
    )

    internal class PresentedDialog(
        val dialog: Dialog,
        val isAlert: Boolean,
        var spec: DialogSpec,
        val hasPromptField: Boolean = false,
        val sheetCanvas: ExactCanvasView? = null,
        val sheetCard: SheetCardLayout? = null,
        val sheetBackdrop: FrameLayout? = null,
        val sheetFieldHost: ExactFieldHost? = null,
        val detentState: SheetDetentState? = null,
        val promptFieldFrame: FrameLayout? = null,
        val alertMessageView: TextView? = null,
        val alertAdapter: AlertActionAdapter? = null,
        var restoreParentDialogId: Int = 0,
        var restoreFieldFocus: ExactFieldHost.SavedFieldFocus? = null,
        var restoreAxFocus: Long = 0L,
        var backCallback: OnBackInvokedCallback? = null,
        var backCallbackGen: Int = 0,
        var predictiveBack: SheetPredictiveBackState? = null,
        var predictiveBackTransformed: Boolean = false,
        var lastDimAmount: Float = DEFAULT_SHEET_DIM,
        var cancelRunnable: Runnable? = null,
        var programmaticDismiss: Boolean = false,
        var replacedByRecreation: Boolean = false,
        var lastCardW: Int = -1,
        var lastCardH: Int = -1,
        var lastAvailW: Int = -1,
        var lastAvailH: Int = -1,
        /** How far a sheet as tall as the window goes on behind the status bar. */
        var reach: Int = 0,
        /** Whether the window goes on behind a camera cutout, as a full-size sheet needs. */
        var fillsCutout: Boolean = false,
        var backdropInsetsApplied: Boolean = false,
        var lastCardGravity: Int = 0,
        var lastSurfaceBg: Int = Int.MIN_VALUE,
        var lastGround: Int = Int.MIN_VALUE,
        var contentHeightDp: Float = 0f,
        var barInsets: SheetBarInsets = SheetBarInsets(0, 0),
        var lastBars: SheetBars? = null,
        var surfaceLuminance: Float? = null,
        var lastTopRadius: Float = -1f,
        var lastBottomRadius: Float = -1f,
    ) {
        var sheetNativeViewHost: NativeViewHostSlot? = null

        fun destroyNativeViews() {
            if (!EXACT_NATIVE_VIEWS_ENABLED) return
            try {
                sheetNativeViewHost?.onDestroyNativeViewHost()
            } catch (t: Throwable) {
                android.util.Log.w("Exact", "sheet native view destroy failed error=${t::class.java.simpleName}")
            }
        }
    }

    private val specs = HashMap<Int, DialogSpec>(4)
    private val openOrder = ArrayList<Int>(4)
    internal val presented = LinkedHashMap<Int, PresentedDialog>(4)
    private var lastDarkMode: Boolean = false
    internal var activityActive: Boolean = false
    // Holds the target topmost dialog during `sync()` so lower dialogs re-presented in a stack
    // do not transiently treat themselves as topmost before upper dialogs finish presenting.
    private var syncTargetTopmostId: Int = 0

    fun clear() {
        specs.clear()
        openOrder.clear()
    }

    /** Reset sheet native-view bindings on publication refusal without dismissing unrelated dialogs. */
    fun resetNativeViews() {
        if (!EXACT_NATIVE_VIEWS_ENABLED) return
        for (record in presented.values.toList()) {
            try {
                record.sheetNativeViewHost?.resetAllNativeViews()
            } catch (t: Throwable) {
                android.util.Log.w("Exact", "sheet native view reset failed error=${t::class.java.simpleName}")
            }
        }
    }

    fun isDialogOpen(nodeId: Int): Boolean = specs[nodeId]?.open == true

    fun hasOpenDialog(): Boolean = presented.isNotEmpty() || hasDesiredOpenDialog()

    fun hasDesiredOpenDialog(): Boolean = openOrder.any(::isDialogOpen)

    fun topFields(): ExactFieldHost? = presented[topmostPresentedId()]?.sheetFieldHost
    fun topWindow(): Window? = presented[topmostPresentedId()]?.dialog?.window
    fun topCanvas(): ExactCanvasView? = presented[topmostPresentedId()]?.sheetCanvas

    // Finish the sheets after a reveal has replaced any scroll write in the same scene.
    fun onSceneUpdated() {
        for (held in presented.values) held.sheetCanvas?.onSceneUpdated()
    }

    private fun topmostPresentedId(): Int =
        openOrder.lastOrNull(presented::containsKey) ?: presented.keys.lastOrNull() ?: 0

    internal fun restoreFocusAfterDismiss(record: PresentedDialog) {
        if (activity.isFinishing || activity.isDestroyed) return
        if (record.restoreParentDialogId == 0) {
            if (presented.isEmpty() && !hasDesiredOpenDialog()) {
                onRestoreHostFocus(record.restoreFieldFocus, record.restoreAxFocus)
            }
            return
        }
        val parent = presented[record.restoreParentDialogId] ?: return
        if (topmostPresentedId() != record.restoreParentDialogId) return
        parent.sheetFieldHost?.restoreDeferredFocus()
        record.restoreFieldFocus?.let { parent.sheetFieldHost?.restoreFocusIfLive(it) }
        if (record.restoreAxFocus != 0L) {
            parent.sheetCanvas?.restoreAccessibilityTarget(record.restoreAxFocus)
        }
    }

    internal fun isTopmostDialog(nodeId: Int): Boolean {
        val topId = if (syncTargetTopmostId != 0) syncTargetTopmostId else topmostPresentedId()
        return topId == nodeId
    }

    /** Whether accessibility services reach a dialog, or the page for zero. */
    internal fun isExposed(nodeId: Int): Boolean {
        if (if (nodeId == 0) !hasOpenDialog() else isTopmostDialog(nodeId)) return true
        // A modal that is closing still covers what is under it.
        if (!POPOVERS || presented.values.any { !it.spec.popover && it.spec.node !in openOrder }) return false
        return isUnderPopoversOnly(openOrder, nodeId) { specs[it]?.popover == true }
    }

    /** Whether Escape presses a button in a dialog, or on the page for zero, rather than close what is in front. */
    internal fun leavesEscape(nodeId: Int): Boolean =
        isTopmostDialog(nodeId) || specs[topmostPresentedId()]?.closedby == 0

    /** How far a dialog is in front of the page, which is zero. */
    internal fun depth(nodeId: Int): Int = openOrder.indexOf(nodeId) + 1

    fun onActivityActiveChanged(active: Boolean) {
        activityActive = active
        notifySheetSurfaceActivity()
    }

    fun syncAccessibilityTrackingBeforeDelta() {
        for ((id, held) in presented) if (isExposed(id)) held.sheetCanvas?.syncAccessibilityTrackingBeforeDelta()
    }

    private fun notifySheetSurfaceActivity() {
        val topId = topmostPresentedId()
        for ((id, held) in presented) {
            held.sheetCanvas?.onSurfaceActivityChanged(activityActive && id == topId)
        }
    }

    internal fun notifyAllSurfaceActivity() {
        notifySheetSurfaceActivity()
        onSurfaceActivityChanged()
    }

    fun layoutFrame() {
        for (held in presented.values) held.sheetCanvas?.layoutFrame()
    }

    fun sheetCanvasFor(node: SceneNode): ExactCanvasView? {
        if (presented.isEmpty()) return null
        var id = node.id
        while (id != 0) {
            presented[id]?.sheetCanvas?.let { return it }
            id = scene.nodes[id]?.parentId ?: return null
        }
        return null
    }

    fun invalidateCanvases(pictures: List<String> = emptyList()) {
        for (held in presented.values) {
            held.sheetCanvas?.invalidate()
            if (INLINE_ATOMS) held.sheetFieldHost?.redrawPills(pictures)
        }
    }

    private var pendingThemeRebuild: Boolean = false

    fun onThemeChanged(darkMode: Boolean, syncingDialogs: Boolean) {
        // Insets and local scroll can run before sync rebuilds the alerts.
        lastDarkMode = darkMode
        pendingThemeRebuild = true
        if (syncingDialogs) return
        // The next scene updates the fields and native views, once its sync has chosen the top sheet.
        // Earlier, a sheet that is about to close could take the next one's autofocus.
        for ((id, held) in presented) {
            if (held.isAlert) continue
            held.sheetCanvas?.invalidate()
            val spec = specs[id]
            if (spec != null && spec.open) updateCard(held, spec, darkMode)
        }
    }

    private var hostPaused: Boolean = false
    private var awaitingRecoverySync: Boolean = false

    fun onPausePredictiveBack() {
        hostPaused = true
        for (held in presented.values) {
            detachBackHandler(held)
            if (!held.isAlert && (held.predictiveBackTransformed || held.lastDimAmount != DEFAULT_SHEET_DIM)) {
                resetSheetPredictiveBackVisuals(held)
            }
        }
    }

    fun onResumePredictiveBack() {
        hostPaused = false
        if (awaitingRecoverySync || Build.VERSION.SDK_INT < 33) return
        for (held in presented.values) {
            if (held.dialog.isShowing && held.backCallback == null) attachBackHandler(held)
        }
    }

    fun cancelPredictiveBackImmediate() {
        awaitingRecoverySync = true
        for (held in presented.values) {
            detachBackHandler(held)
            if (!held.isAlert && (held.predictiveBackTransformed || held.lastDimAmount != DEFAULT_SHEET_DIM)) {
                resetSheetPredictiveBackVisuals(held)
            }
        }
    }

    internal fun chooseAlertAction(record: PresentedDialog, act: AlertActionSpec?) {
        if (presented[record.spec.node] !== record) return
        // Neither a press nor Return blurs the editor, and only a blur commits a `change` draft.
        // The draft can enable the action, so the engine decides after it runs `change`.
        record.sheetFieldHost?.run {
            endComposition()
            for ((id, field) in bindings) {
                field.view.clearFocus()
                // A service can set text without focusing the editor.
                finishChange(id, field)
            }
        }
        if (act == null) return
        val rev = scene.revision
        owner.execute {
            val h = handleProvider()
            if (h != 0L) {
                DialogNative.activateDialogAction(h, rev, act.node, act.generation, nowMsProvider())
                onDrainOwner()
            }
        }
    }

    internal fun dispatchDismissDialog(dialogNode: Int, gen: Int, outsideTarget: Int = 0, light: Boolean = true) {
        // The element that is held can leave with the dialog.
        if (POINTER_EVENTS) presented[dialogNode]?.sheetCanvas?.pointers?.takeAway()
        owner.execute {
            val h = handleProvider()
            if (h != 0L) {
                if (POPOVERS && outsideTarget != 0) {
                    dismissPopover(h, dialogNode, gen, outsideTarget, nowMsProvider())
                } else {
                    DialogNative.dismissDialog(h, dialogNode, gen, light, nowMsProvider())
                }
                onDrainOwner()
            }
        }
    }

    private fun dispatchDismissDialogWithSettle(
        dialogNode: Int,
        gen: Int,
        light: Boolean = true,
        onSettled: () -> Unit,
    ) {
        owner.execute {
            val h = handleProvider()
            if (h != 0L) {
                DialogNative.dismissDialog(h, dialogNode, gen, light, nowMsProvider())
            }
            val settle = onDrainOwnerAndSettle
            if (settle != null) {
                settle(onSettled)
            } else {
                if (h != 0L) onDrainOwner()
                activity.postOwnerResult {
                    if (!activity.isFinishing && !activity.isDestroyed) onSettled()
                }
            }
        }
    }

    private fun invalidateSheetsForStacking() {
        for (held in presented.values) {
            if (!held.isAlert) invalidateSheetBack(held)
        }
    }

    private fun invalidateSheetBack(record: PresentedDialog) {
        record.cancelRunnable?.let { record.sheetCard?.removeCallbacks(it) }
        record.cancelRunnable = null
        record.predictiveBack?.invalidateActiveSwipe()
        resetSheetPredictiveBackVisuals(record)
    }

    private fun applySheetPredictiveBackFrame(record: PresentedDialog) {
        val card = record.sheetCard ?: return
        val pb = record.predictiveBack
        if (pb == null || !pb.isActive) {
            resetSheetPredictiveBackVisuals(record)
            return
        }
        val density = activity.resources.displayMetrics.density
        val w = if (card.width > 0) card.width.toFloat() else record.lastCardW.coerceAtLeast(1).toFloat()
        val frame = computeSheetPredictiveBackFrame(
            rawProgress = pb.progress,
            swipeEdge = pb.swipeEdge,
            cardWidthPx = w,
            cardHeightPx = card.frameHeightPx().toFloat(),
            navigationInsetPx = card.paddingBottom,
            density = density,
            centered = record.spec.kind == 3,
            popover = record.spec.popover,
        )
        card.pivotX = frame.pivotXPx
        card.pivotY = frame.pivotYPx
        card.scaleX = frame.scaleX
        card.scaleY = frame.scaleY
        card.translationX = frame.txPx
        card.translationY = frame.tyPx
        record.predictiveBackTransformed = true
        if (!record.spec.popover && record.dialog.isShowing && abs(frame.dimAmount - record.lastDimAmount) >= 0.015f) {
            record.lastDimAmount = frame.dimAmount
            record.dialog.window?.let {
                if (DIALOG_BACKDROPS) it.dim(frame.dimAmount, record.spec) else it.setDimAmount(frame.dimAmount)
            }
        }
    }

    private fun resetSheetPredictiveBackVisuals(record: PresentedDialog) {
        val card = record.sheetCard
        if (card != null &&
            (record.predictiveBackTransformed || card.translationX != 0f || card.translationY != 0f || card.scaleX != 1f || card.scaleY != 1f)
        ) {
            card.translationX = 0f
            card.translationY = 0f
            card.scaleX = 1f
            card.scaleY = 1f
            card.resetPivot()
        }
        record.predictiveBackTransformed = false
        if (!record.isAlert && record.dialog.isShowing && record.lastDimAmount != DEFAULT_SHEET_DIM) {
            record.lastDimAmount = DEFAULT_SHEET_DIM
            record.dialog.window?.let {
                if (DIALOG_BACKDROPS) it.dim(DEFAULT_SHEET_DIM, record.spec) else it.setDimAmount(DEFAULT_SHEET_DIM)
            }
        }
    }

    private fun resetSheetPredictiveBack(record: PresentedDialog) {
        record.cancelRunnable?.let { record.sheetCard?.removeCallbacks(it) }
        record.cancelRunnable = null
        val pb = record.predictiveBack
        val wasActive = pb?.isActive == true
        pb?.resetImmediate()
        if (wasActive || record.predictiveBackTransformed) {
            resetSheetPredictiveBackVisuals(record)
        }
    }

    private fun startSheetCancelSettle(record: PresentedDialog) {
        val card = record.sheetCard
        val pb = record.predictiveBack
        if (card == null || pb == null) {
            pb?.resetImmediate()
            return
        }
        record.cancelRunnable?.let { card.removeCallbacks(it) }
        val runnable = object : Runnable {
            override fun run() {
                if (presented[record.spec.node] !== record || !card.isAttachedToWindow) {
                    record.cancelRunnable = null
                    pb.resetImmediate()
                    return
                }
                val more = pb.stepCancel(SystemClock.uptimeMillis())
                applySheetPredictiveBackFrame(record)
                if (more) {
                    card.postOnAnimation(this)
                } else {
                    record.cancelRunnable = null
                }
            }
        }
        record.cancelRunnable = runnable
        card.postOnAnimation(runnable)
    }

    /** Parse optional trailing `EXDG` dialog block emitted by `android/hybrid/src/dialogs.rs`. */
    fun applyTail(buf: ByteBuffer) {
        val decoded = decodeTail(buf) ?: return
        specs.clear()
        openOrder.clear()
        for (row in decoded.first) {
            specs[row.node] = row
        }
        openOrder.addAll(decoded.second)
    }

    fun sync(darkMode: Boolean, commands: ByteBuffer?) {
        awaitingRecoverySync = false
        val themeChanged = pendingThemeRebuild || darkMode != lastDarkMode
        pendingThemeRebuild = false
        lastDarkMode = darkMode
        if (activity.isFinishing || activity.isDestroyed) {
            dismissAll()
            return
        }
        val desiredOrder = openOrder.filterTo(ArrayList(openOrder.size), ::isDialogOpen)
        val desiredSet = desiredOrder.toHashSet()
        if (ROUTE_SHEETS) followRoutes()

        for (held in ArrayList(presented.values)) {
            val again = specs[held.spec.node]?.takeIf { it.reopened }
            if (again == null && held.spec.node in desiredSet) continue
            again?.reopened = false
            // Android posts onDismiss after this batch has already cleared the field.
            if (FIELD_COMMANDS && activityActive &&
                commands?.blursField(
                    held.restoreParentDialogId, desiredOrder.lastOrNull() ?: 0, held.restoreFieldFocus?.nodeId ?: 0
                ) == true
            ) held.restoreFieldFocus = null
            dismissProgrammatically(held.spec.node)
        }

        // Preserve modal stack z-order: if any dialog at index `k` needs recreation (generation,
        // kind, theme, prompt-field presence, or alert shape changed), dismiss `k` and every dialog
        // above `k` so re-showing in `desiredOrder` restores exact bottom-to-top stacking.
        var rebuildFrom = desiredOrder.size
        for (i in desiredOrder.indices) {
            val id = desiredOrder[i]
            val spec = specs[id] ?: continue
            val held = presented[id]
            if (held == null) {
                rebuildFrom = minOf(rebuildFrom, i)
                break
            }
            val promptField = isNativeAlert(spec.kind) && hasEditableDescendant(spec.node)
            val keep = held.spec.generation == spec.generation &&
                held.spec.kind == spec.kind && held.spec.popover == spec.popover &&
                (!held.isAlert || (!themeChanged && held.hasPromptField == promptField && sameAlertShape(held.spec, spec)))
            if (!keep) {
                rebuildFrom = minOf(rebuildFrom, i)
                break
            }
        }
        var preservedRestore: HashMap<Int, PreservedRestore>? = null
        if (rebuildFrom < desiredOrder.size) {
            preservedRestore = HashMap(desiredOrder.size - rebuildFrom)
            for (i in desiredOrder.size - 1 downTo rebuildFrom) {
                val rid = desiredOrder[i]
                presented[rid]?.let { old ->
                    old.replacedByRecreation = true
                    preservedRestore[rid] = PreservedRestore(
                        parentDialogId = old.restoreParentDialogId,
                        fieldFocus = old.restoreFieldFocus,
                        axFocus = old.restoreAxFocus,
                        generation = old.spec.generation,
                        wasAlert = old.isAlert,
                        ownFieldFocus = old.sheetFieldHost?.focusedField(),
                        ownAxFocus = old.sheetCanvas?.focusedAccessibilityTarget() ?: 0L,
                        ownLiveState = old.sheetCanvas?.exportAccessibilityLiveState(),
                        ownSelectedDetent = old.detentState?.selected,
                    )
                }
                dismissProgrammatically(rid)
            }
        }

        syncTargetTopmostId = desiredOrder.lastOrNull() ?: 0
        try {
            for (id in desiredOrder) {
                val spec = specs[id] ?: continue
                val held = presented[id]
                if (held == null) {
                    present(spec, darkMode, preservedRestore?.get(id))
                } else {
                    if (DIALOG_BACKDROPS && held.sheetBackdrop != null && held.spec.backdrop != spec.backdrop) {
                        held.dialog.window?.dim(held.lastDimAmount, spec)
                    }
                    held.spec = spec
                    if (held.isAlert) {
                        updateAlert(held, spec, darkMode)
                    } else {
                        held.sheetCanvas?.applyAuthoredScroll()
                        updateSheet(held, spec, darkMode)
                    }
                    if (!hostPaused && held.dialog.isShowing && held.backCallback == null) {
                        attachBackHandler(held)
                    }
                }
            }
        } catch (t: Throwable) {
            if (EXACT_NATIVE_VIEWS_ENABLED) dismissAll()
            throw t
        } finally {
            syncTargetTopmostId = 0
        }
        notifyAllSurfaceActivity()
    }

    /** A push inside a route's sheet changes the page that its window shows. */
    private fun followRoutes() {
        for (spec in specs.values) {
            if (!spec.routed || presented.containsKey(spec.node)) continue
            val held = presented.values.firstOrNull { it.spec.root == spec.root } ?: continue
            presented.remove(held.spec.node)
            for (above in presented.values) {
                if (above.restoreParentDialogId == held.spec.node) above.restoreParentDialogId = spec.node
            }
            held.spec = spec
            presented[spec.node] = held
            held.sheetCanvas?.renderRootOverride = spec.node
            // Only the first page can have a fitted height. The next layout reports the card's height for the others.
            held.sheetBackdrop?.requestLayout()
            // A Back gesture that began on the old page must not pop the new one.
            if (held.predictiveBack?.phase != SheetPredictiveBackState.Phase.COMMITTING) invalidateSheetBack(held)
        }
    }

    /** The first page of a route's sheet gives its fitted height, and a push keeps the last one. */
    private fun contentHeightDp(record: PresentedDialog): Float {
        val spec = record.spec
        if (!spec.pushed || record.contentHeightDp == 0f) {
            record.contentHeightDp = scene.nodes[if (spec.routed) spec.root else spec.node]?.height ?: 0f
        }
        return record.contentHeightDp
    }

    fun onDestroy() {
        dismissAll()
    }

    private fun isNativeAlert(kind: Int): Boolean = kind == 0 || kind == 2

    internal fun hasEditableDescendant(dialogNodeId: Int): Boolean {
        if (scene.editableIds.isEmpty()) return false
        for (eid in scene.editableIds) {
            var cur = eid
            var depth = 0
            while (cur != 0 && depth < MAX_SCENE_DEPTH) {
                if (cur == dialogNodeId) return true
                val node = scene.nodes[cur] ?: break
                if (cur != eid && node.isDialogRoot) break
                cur = node.parentId
                depth++
            }
        }
        return false
    }

    private fun present(spec: DialogSpec, darkMode: Boolean, preserved: PreservedRestore? = null) {
        invalidateSheetsForStacking()
        if (isNativeAlert(spec.kind)) {
            presentAlert(spec, darkMode, preserved)
        } else {
            presentSheet(spec, darkMode, preserved)
        }
    }

    internal fun resolveRestoreTarget(preserved: PreservedRestore?): PreservedRestore {
        val parentDialogId = topmostPresentedId()
        if (preserved != null && preserved.parentDialogId == parentDialogId) {
            return preserved
        }
        val parentDialog = if (parentDialogId != 0) presented[parentDialogId] else null
        val restoreField = if (parentDialog != null) {
            parentDialog.sheetFieldHost?.focusedField()
        } else {
            onCaptureHostFieldFocus()
        }
        val restoreAx = if (parentDialog != null) {
            parentDialog.sheetCanvas?.focusedAccessibilityTarget() ?: 0L
        } else {
            hostCanvas().focusedAccessibilityTarget()
        }
        return PreservedRestore(parentDialogId, restoreField, restoreAx)
    }

    /** The release of Back or Escape. */
    private fun goBack(record: PresentedDialog, event: KeyEvent) {
        if (event.action != KeyEvent.ACTION_UP || event.isCanceled || event.repeatCount != 0 ||
            hostPaused || awaitingRecoverySync || presented[record.spec.node] !== record
        ) return
        if (!(TEXT_SELECTION && record.sheetCanvas?.let { scene.endSelection(it) } == true) &&
            record.spec.closedby != 0 &&
            record.predictiveBack?.phase != SheetPredictiveBackState.Phase.COMMITTING
        ) {
            dispatchDismissDialog(record.spec.node, record.spec.generation, light = !record.spec.routed)
        }
    }

    internal fun attachBackAndShowListeners(dialog: Dialog, record: PresentedDialog) {
        var escaping = false
        dialog.setOnKeyListener { _, keyCode, event ->
            if (KEY_SURFACES) scene.releaseKey(event)
            when {
                keyCode == KeyEvent.KEYCODE_BACK -> goBack(record, event)
                SHORTCUTS && scene.pressShortcut(dialog.window!!, event, this, onPress) -> {}
                keyCode != KeyEvent.KEYCODE_ESCAPE -> return@setOnKeyListener false
                else -> {
                    // The focused view hears Escape first. The dialog closes only if that view left the press.
                    val used = dialog.window!!.superDispatchKeyEvent(event)
                    if (event.action == KeyEvent.ACTION_DOWN) {
                        if (event.repeatCount == 0) escaping = !used && event.hasNoModifiers()
                    } else if (escaping) {
                        escaping = false
                        goBack(record, event)
                    }
                }
            }
            true
        }
        // Register API 33+ OnBackInvokedCallback inside OnShowListener (after Dialog.onStart) so
        // it sits LIFO-top over Android's default dialog back callback. API 34+ sheets and centered
        // modals use OnBackAnimationCallback for interactive Predictive Back previews.
        dialog.setOnShowListener {
            if (Build.VERSION.SDK_INT >= 33 && presented[record.spec.node] === record) {
                attachBackHandler(record)
            }
            if (presented[record.spec.node] === record) {
                notifyAllSurfaceActivity()
                // Android spends the first arrow key on giving a window the focus.
                if (SHORTCUTS && dialog.currentFocus == null) record.sheetCanvas?.requestFocus()
            }
        }
    }

    private fun attachBackHandler(record: PresentedDialog) {
        if (hostPaused || awaitingRecoverySync || Build.VERSION.SDK_INT < 33) return
        if (record.backCallback != null || presented[record.spec.node] !== record || !specs.containsKey(record.spec.node)) return
        val dialog = record.dialog
        val gen = ++record.backCallbackGen
        val cb: OnBackInvokedCallback = if (!record.isAlert && record.sheetCard != null && Build.VERSION.SDK_INT >= 34) {
                    val pb = record.predictiveBack ?: SheetPredictiveBackState().also { record.predictiveBack = it }
                    Api34SheetBackCallback.create(
                        onStarted = { edge, _ ->
                            if (record.backCallbackGen != gen || presented[record.spec.node] !== record) return@create
                            val isTopmost = topmostPresentedId() == record.spec.node
                            if (isTopmost && pb.phase != SheetPredictiveBackState.Phase.COMMITTING) {
                                record.cancelRunnable?.let { record.sheetCard.removeCallbacks(it) }
                                record.cancelRunnable = null
                            }
                            val dismissable = isTopmost && record.spec.closedby != 0
                            if (pb.startOnCanvas(record.sheetCanvas, edge, !ValueAnimator.areAnimatorsEnabled(), dismissable)) {
                                applySheetPredictiveBackFrame(record)
                            } else if (!pb.isActive) {
                                resetSheetPredictiveBackVisuals(record)
                            }
                        },
                        onProgressed = { progress, edge, _ ->
                            if (record.backCallbackGen != gen || presented[record.spec.node] !== record || topmostPresentedId() != record.spec.node) return@create
                            if (pb.onProgressed(progress, edge)) applySheetPredictiveBackFrame(record)
                        },
                        onCancelled = {
                            if (record.backCallbackGen != gen || presented[record.spec.node] !== record) return@create
                            if (pb.onCancelled(SystemClock.uptimeMillis())) {
                                startSheetCancelSettle(record)
                            } else if (!pb.isActive) {
                                resetSheetPredictiveBack(record)
                            }
                        },
                        onInvoked = {
                            if (record.backCallbackGen != gen || presented[record.spec.node] !== record) return@create
                            if (topmostPresentedId() != record.spec.node || record.spec.closedby == 0) {
                                resetSheetPredictiveBack(record)
                                return@create
                            }
                            val token = pb.invokeOnCanvas(record.sheetCanvas)
                            if (token == 0L) {
                                if (!pb.isActive) resetSheetPredictiveBackVisuals(record)
                                return@create
                            }
                            record.cancelRunnable?.let { record.sheetCard.removeCallbacks(it) }
                            val safety = Runnable {
                                if (presented[record.spec.node] === record && pb.onCommitTimeout(token)) {
                                    record.cancelRunnable = null
                                    resetSheetPredictiveBackVisuals(record)
                                }
                            }
                            record.cancelRunnable = safety
                            record.sheetCard.postDelayed(safety, SHEET_COMMIT_SAFETY_TIMEOUT_MS)
                            dispatchDismissDialogWithSettle(record.spec.node, record.spec.generation, !record.spec.routed) {
                                if (presented[record.spec.node] !== record) return@dispatchDismissDialogWithSettle
                                if (record.cancelRunnable === safety) {
                                    record.sheetCard.removeCallbacks(safety)
                                    record.cancelRunnable = null
                                }
                                if (pb.onDismissRefused(token, SystemClock.uptimeMillis())) {
                                    startSheetCancelSettle(record)
                                } else if (!pb.isActive) {
                                    resetSheetPredictiveBackVisuals(record)
                                }
                            }
                        },
                    )
                } else {
                    OnBackInvokedCallback {
                        if (record.backCallbackGen == gen && presented[record.spec.node] === record &&
                            topmostPresentedId() == record.spec.node && record.spec.closedby != 0
                        ) dispatchDismissDialog(record.spec.node, record.spec.generation, light = !record.spec.routed)
                    }
                }
        try {
            dialog.onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, cb)
            record.backCallback = cb
        } catch (e: Throwable) {
            record.backCallback = null
            android.util.Log.w("Exact", "dialog back callback registration failed", e)
        }
    }

    internal fun detachBackHandler(record: PresentedDialog) {
        record.backCallbackGen++
        record.cancelRunnable?.let { record.sheetCard?.removeCallbacks(it) }
        record.cancelRunnable = null
        record.predictiveBack?.resetImmediate()
        if (Build.VERSION.SDK_INT >= 33) {
            record.backCallback?.let { cb ->
                record.backCallback = null
                try {
                    record.dialog.onBackInvokedDispatcher.unregisterOnBackInvokedCallback(cb)
                } catch (_: Throwable) {
                }
            }
        }
    }

    internal fun installOutsideTouchInterceptor(dialog: Dialog, record: PresentedDialog) {
        val win = dialog.window ?: return
        val base = win.callback ?: return
        win.callback = object : Window.Callback by base {
            override fun dispatchTouchEvent(event: MotionEvent): Boolean {
                val spec = record.spec
                if (presented[spec.node] === record && spec.closedby == 2 &&
                    record.predictiveBack?.phase != SheetPredictiveBackState.Phase.COMMITTING
                ) {
                    if (POPOVERS && spec.popover && event.actionMasked == MotionEvent.ACTION_OUTSIDE) {
                        val parent = presented[record.restoreParentDialogId]?.sheetCanvas ?: hostCanvas()
                        dispatchDismissDialog(spec.node, spec.generation, parent.outsidePressTarget(event))
                        return true
                    }
                    // Intercept a modal alert's outside tap before Android cancels it.
                    if (record.isAlert && event.actionMasked == MotionEvent.ACTION_DOWN &&
                        (event.x < 0 || event.y < 0 || event.x > win.decorView.width || event.y > win.decorView.height)
                    ) {
                        dispatchDismissDialog(spec.node, spec.generation)
                        return true
                    }
                }
                return base.dispatchTouchEvent(event)
            }
        }
    }

    private fun applySheetCardHeight(record: PresentedDialog, hPx: Int) {
        val card = record.sheetCard ?: return
        val clamped = hPx.coerceAtLeast(1)
        if (clamped == record.lastCardH) return
        val lp = (card.layoutParams as? FrameLayout.LayoutParams) ?: return
        lp.setSheetHeight(clamped, card.paddingBottom)
        card.layoutParams = lp
        record.lastCardH = clamped
        if (FULL_SIZE_SHEETS && record.spec.fullSize) {
            scene.nodes[record.spec.node]?.let { paintCard(record, record.spec, it, lastDarkMode, card.density) }
        }
    }

    private fun presentSheet(spec: DialogSpec, darkMode: Boolean, preserved: PreservedRestore? = null) {
        val density = activity.resources.displayMetrics.density
        val dialog = Dialog(activity)
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE)
        dialog.setCancelable(false)
        dialog.setCanceledOnTouchOutside(false)

        val backdrop = (if (spec.popover) FrameLayout(activity) else KeyboardBackdrop(activity)).apply {
            if (spec.kind == 1) clipToPadding = false
        }
        val detentState = if (spec.kind == 1) SheetDetentState() else null
        var recordRef: PresentedDialog? = null
        // Layout and inset changes update this height before the next drag sample.
        val availableHeight = { recordRef?.lastAvailH ?: 1 }
        val stops = {
            val r = recordRef
            detentState?.resolveStopsPx(r?.let(::contentHeightDp) ?: 0f, availableHeight(), density, r?.reach ?: 0)
                ?: IntArray(0)
        }
        val card = SheetCardLayout(
            context = activity,
            detentState = detentState,
            canDrag = {
                recordRef.let { it != null && presented[it.spec.node] === it } && detentState?.canDrag == true
            },
            canDismiss = {
                val r = recordRef
                r != null && presented[r.spec.node] === r && detentState?.canDismiss == true &&
                    r.predictiveBack?.phase != SheetPredictiveBackState.Phase.COMMITTING
            },
            isBlockedByPredictiveBack = { recordRef?.predictiveBack?.blocksInteraction == true },
            resolveStopsPx = stops,
            availableHeightPx = if (FULL_SIZE_SHEETS) {
                { maxOf(availableHeight(), stops().lastOrNull() ?: 1) }
            } else {
                availableHeight
            },
            onApplyHeightPx = { hPx -> recordRef?.let { applySheetCardHeight(it, hPx) } },
            onDragDismiss = {
                val r = recordRef
                if (r != null && presented[r.spec.node] === r) {
                    dispatchDismissDialogWithSettle(r.spec.node, r.spec.generation) {
                        if (presented[r.spec.node] === r) {
                            r.sheetCard?.animateToSelectedDetent()
                        }
                    }
                }
            },
            gradients = scene.gradients,
        )
        card.clipToOutline = true
        lateinit var sheetCanvas: ExactCanvasView
        lateinit var sheetFields: ExactFieldHost
        val isOwnSurfaceActive: () -> Boolean = {
            activityActive && recordRef.let { it != null && presented[it.spec.node] === it && isTopmostDialog(it.spec.node) }
        }
        val isOwnSurfaceExposed: () -> Boolean = {
            activityActive && recordRef.let { it != null && presented[it.spec.node] === it && isExposed(it.spec.node) }
        }
        val recreatedSameSheet = preserved != null && !preserved.wasAlert && preserved.generation == spec.generation
        var sheetNativeViews: NativeViewHostSlot? = null
        sheetCanvas = ExactCanvasView(
            context = activity,
            scene = scene,
            measurer = measurer,
            images = images,
            vectors = vectors,
            themeState = themeState,
            onPress = onPress,
            onScrollReport = { nodeId, offset -> onScrollReport(sheetCanvas, nodeId, offset) },
            onGestureCommit = { rev, node, gen, wireKind, payload ->
                onGestureCommit(sheetCanvas, rev, node, gen, wireKind, payload)
            },
            onLocalScroll = {
                sheetFields.sync(lastDarkMode)
                if (EXACT_NATIVE_VIEWS_ENABLED) sheetNativeViews?.syncNativeViewHost()
                onSheetLocalScroll()
            },
        ).apply {
            isDarkMode = spec.panelDark ?: darkMode
            renderRootOverride = spec.node
            if (PRESS_DETAIL || CONTEXT_MENUS || POINTER_EVENTS || PINCHES) pressViewport = hostCanvas()
            if (recreatedSameSheet) {
                importAccessibilityLiveState(preserved!!.ownLiveState)
            } else {
                enableImmediateLiveAnnouncements()
            }
            isAnnouncementSurfaceActive = isOwnSurfaceExposed
        }
        sheetFields = onCreateSheetFieldHost(card.content, sheetCanvas, isOwnSurfaceActive)

        val restore = resolveRestoreTarget(preserved)
        val record = PresentedDialog(
            dialog = dialog,
            isAlert = false,
            spec = spec,
            sheetCanvas = sheetCanvas,
            sheetCard = card,
            sheetBackdrop = backdrop.takeUnless { spec.popover },
            sheetFieldHost = sheetFields,
            detentState = detentState,
            restoreParentDialogId = restore.parentDialogId,
            restoreFieldFocus = restore.fieldFocus,
            restoreAxFocus = restore.axFocus,
        )
        recordRef = record
        record.sheetBackdrop?.setOnApplyWindowInsetsListener { v, insets ->
            val sys = insets.sheetInsets(cutout = FULL_SIZE_SHEETS && record.fillsCutout)
            v.setPadding(sys.left, sys.top, sys.right, sys.bottom)
            // On API 29 the decor consumes stable insets before dispatch to the backdrop.
            val bars = if (Build.VERSION.SDK_INT < 30) v.rootWindowInsets ?: insets else insets
            val extension = bars.sheetNavigationExtension(sys.bottom)
            @Suppress("DEPRECATION")
            val taps = bars.tappableElementInsets
            record.barInsets = SheetBarInsets(
                extension, taps.bottom, minOf(sys.left, taps.left), minOf(sys.right, taps.right),
            )
            if (spec.kind == 1) {
                card.setPadding(0, 0, 0, extension)
            }
            record.backdropInsetsApplied = true
            if (presented[record.spec.node] === record) {
                updateSheet(record, record.spec, lastDarkMode, density, publication = false)
            }
            insets
        }
        record.sheetBackdrop?.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ ->
            if (presented[record.spec.node] !== record) return@addOnLayoutChangeListener
            val (availW, availH) = resolveSheetAvailSize(activity, backdrop, record.backdropInsetsApplied)
            val fitted = if (record.spec.pushed) sheetCanvas.height else availH
            detentState?.reportSize(availW, fitted, sheetCanvas.height) { width, height ->
                val (node, generation) = record.spec
                owner.execute {
                    val h = handleProvider()
                    if (h == 0L) return@execute
                    if (DialogNative.resizeSheet(h, node, generation, width / density, height / density)) {
                        onDrainOwner()
                    }
                }
            }
            if (shouldResyncSheetAfterLayout(availW, availH, record.lastAvailW, record.lastAvailH)) {
                backdrop.post {
                    if (presented[record.spec.node] === record) {
                        val (w, h) = resolveSheetAvailSize(activity, backdrop, record.backdropInsetsApplied)
                        if (shouldResyncSheetAfterLayout(w, h, record.lastAvailW, record.lastAvailH)) {
                            updateSheet(record, record.spec, lastDarkMode, density, publication = false)
                        }
                    }
                }
            }
        }
        card.mountCanvas(sheetCanvas, restoring = recreatedSameSheet)
        backdrop.addView(card)
        dialog.setContentView(
            backdrop,
            ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT,
            ),
        )
        dialog.window?.let { win ->
            win.setBackgroundDrawable(ColorDrawable(Color.TRANSPARENT))
            if (POPOVERS && spec.popover) {
                // Android delivers the original gesture to the window below the card.
                win.clearFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND)
                win.addFlags(WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL or WindowManager.LayoutParams.FLAG_WATCH_OUTSIDE_TOUCH)
                installOutsideTouchInterceptor(dialog, record)
                return@let
            }
            win.setLayout(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT)
            win.attributes = win.attributes.apply { configureSheet(Build.VERSION.SDK_INT) }
            win.applyEdgeToEdge(Color.TRANSPARENT)
            if (DIALOG_BACKDROPS) win.dim(DEFAULT_SHEET_DIM, spec) else win.setDimAmount(DEFAULT_SHEET_DIM)
        }
        // A press beside the sheet closes it. TalkBack passes the texts inside a clickable layout by.
        record.sheetBackdrop?.setOnTouchListener { _, event ->
            val closes = presented[record.spec.node] === record &&
                record.spec.closedby == 2 &&
                record.predictiveBack?.phase != SheetPredictiveBackState.Phase.COMMITTING
            if (closes && event.actionMasked == MotionEvent.ACTION_UP) {
                dispatchDismissDialog(record.spec.node, record.spec.generation)
            }
            closes
        }
        attachBackAndShowListeners(dialog, record)
        dialog.setOnCancelListener {
            if (!record.programmaticDismiss && presented[record.spec.node] === record) {
                dispatchDismissDialog(record.spec.node, record.spec.generation)
            }
        }
        dialog.setOnDismissListener {
            detachBackHandler(record)
            card.cancelDetentAnimation()
            record.destroyNativeViews()
            sheetFields.destroy()
            sheetCanvas.destroyGestures()
            if (presented[record.spec.node] === record) {
                presented.remove(record.spec.node)
            }
            notifyAllSurfaceActivity()
            if (!record.replacedByRecreation) {
                restoreFocusAfterDismiss(record)
            }
        }
        try {
            if (EXACT_NATIVE_VIEWS_ENABLED) {
                sheetNativeViews = onCreateSheetNativeViewHost?.invoke(card.content, sheetCanvas)
                record.sheetNativeViewHost = sheetNativeViews
                if (sheetNativeViews != null) {
                    sheetCanvas.setNativeViewTransformListener { sheetNativeViews?.syncNativeViewHost() }
                }
            }
            if (recreatedSameSheet && detentState != null) {
                spec.syncSheet(detentState)
                // The person may have moved the sheet since the route asked.
                if (ROUTE_SHEETS) detentState.follow(spec.stop, spec.request)
                detentState.restore(preserved!!.ownSelectedDetent)
            }
            presented[spec.node] = record
            sheetCanvas.applyAuthoredScroll()
            updateSheet(record, spec, darkMode, density)
            dialog.show()
            if (WINDOW_REQUESTS) dialog.context.secureNewWindow()
            if (recreatedSameSheet) {
                preserved!!.ownFieldFocus?.let { sheetFields.restoreFocusIfLive(it) }
                if (preserved.ownAxFocus != 0L) {
                    sheetCanvas.restoreAccessibilityTarget(preserved.ownAxFocus)
                }
            } else {
                sheetFields.autofocusDialog(spec.node)
                if (KEY_SURFACES) sheetCanvas.autofocusKeys(spec.node)
            }
        } catch (t: Throwable) {
            if (!EXACT_NATIVE_VIEWS_ENABLED) throw t
            presented.remove(spec.node)
            detachBackHandler(record)
            card.cancelDetentAnimation()
            record.destroyNativeViews()
            sheetFields.destroy()
            sheetCanvas.destroyGestures()
            try {
                dialog.setOnDismissListener(null)
                if (dialog.isShowing) dialog.dismiss()
            } catch (_: Throwable) {
            }
            throw t
        }
    }

    private fun updateSheet(
        record: PresentedDialog,
        spec: DialogSpec,
        darkMode: Boolean,
        density: Float = activity.resources.displayMetrics.density,
        publication: Boolean = true,
    ) {
        updateCard(record, spec, darkMode, density)
        record.sheetCanvas?.let { cv ->
            cv.renderRootOverride = spec.node
            cv.syncGesturesFromScene()
        }
        record.sheetFieldHost?.sync(darkMode)
        val pb = record.predictiveBack
        if (pb != null) {
            if (spec.closedby == 0) {
                invalidateSheetBack(record)
            } else if (pb.isActive) {
                applySheetPredictiveBackFrame(record)
            }
        }
        if (EXACT_NATIVE_VIEWS_ENABLED) record.sheetNativeViewHost?.syncNativeViewHost(failClosed = publication)
    }

    /** The box around a sheet's canvas: its size, colours, grabber and system bars. */
    private fun updateCard(
        record: PresentedDialog,
        spec: DialogSpec,
        darkMode: Boolean,
        density: Float = activity.resources.displayMetrics.density,
    ) {
        val backdrop = record.sheetBackdrop
        val node = scene.nodes[spec.node]
        val card = record.sheetCard
        if (card != null && node != null) {
            val panelDark = spec.panelDark ?: darkMode
            record.sheetCanvas?.isDarkMode = panelDark
            val (availW, availH) = resolveSheetAvailSize(activity, backdrop, record.backdropInsetsApplied)
            record.lastAvailW = availW
            record.lastAvailH = availH
            if (FULL_SIZE_SHEETS) {
                record.reach = if (spec.fullSize) backdrop?.paddingTop ?: 0 else 0
                if (record.fillsCutout != spec.fullSize) {
                    record.fillsCutout = spec.fullSize
                    record.dialog.window?.fillCutout(spec.fullSize)
                }
            }
            val detentState = record.detentState
            val detentsChanged = spec.kind == 1 && detentState != null && spec.syncSheet(detentState)
            if (detentsChanged) {
                card.cancelDetentAnimation()
                card.requestLayout()
            }
            val contentDp = contentHeightDp(record)
            val reoffered = ROUTE_SHEETS && detentState?.arrange(contentDp, availH, density) == true
            val followed = ROUTE_SHEETS && detentState?.follow(spec.stop, spec.request) == true
            val asked = (SHEET_STOPS && reoffered || followed) && record.lastCardH > 0
            if (asked) {
                card.cancelDetentAnimation()
                card.animateToSelectedDetent()
            }
            val jumps = detentsChanged && !asked
            val wPx = if (node.width > 0f) ceil(node.width * density).toInt().coerceIn(1, availW) else availW
            val hPx = if (spec.kind == 1 && detentState != null) {
                detentState.currentHeightPx(contentDp, availH, density, record.reach)
            } else if (contentDp > 0f) {
                ceil(contentDp * density).toInt().coerceIn(1, availH)
            } else {
                (availH * 0.5f).roundToInt().coerceAtLeast(1)
            }
            val gravity = if (spec.kind == 3) Gravity.CENTER else (Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL)
            val applyHeight = !card.isDraggingDetent || jumps
            if (applyHeight && card.shouldCancelAnimatorForTarget(hPx, jumps)) {
                card.cancelHeightAnimator()
            }
            val keepRunningAnim = applyHeight && !jumps && card.isAnimatingToHeight(hPx)
            val targetH = if (applyHeight && !keepRunningAnim) hPx else record.lastCardH.coerceAtLeast(1)
            val lp = card.layoutParams as FrameLayout.LayoutParams
            if (wPx != record.lastCardW || targetH != record.lastCardH ||
                gravity != record.lastCardGravity || lp.bottomMargin != -card.paddingBottom
            ) {
                lp.width = wPx
                lp.setSheetHeight(targetH, card.paddingBottom)
                lp.gravity = gravity
                card.layoutParams = lp
                if (POPOVERS && spec.popover) record.dialog.window?.setLayout(wPx, targetH)
                record.lastCardW = wPx
                record.lastCardH = targetH
                record.lastCardGravity = gravity
            }
            if (spec.kind == 1 && detentState != null) {
                card.syncGrabber(
                    visible = detentState.grabberVisible,
                    pillArgb = grabberPillArgb(themeState.onSurfaceArgb(panelDark)),
                    canCycle = detentState.canCycle(contentDp, availH, density),
                    insetPx = detentState.handleInsetPx(contentDp, availH, density),
                )
            } else {
                card.syncGrabber(visible = false, pillArgb = 0, canCycle = false)
            }
            paintCard(record, spec, node, darkMode, density)
        }
    }

    /** The surface of a card, its corners and the icons over it. All follow the top edge of a full-size sheet. */
    private fun paintCard(record: PresentedDialog, spec: DialogSpec, node: SceneNode, darkMode: Boolean, density: Float) {
        val card = record.sheetCard ?: return
        val backdrop = record.sheetBackdrop
        val fullSize = FULL_SIZE_SHEETS && spec.fullSize
        val surfaceBg = node.sheetCardColor(themeState.sheetSurfaceArgb(spec.panelDark ?: darkMode))
        val overlap = if (fullSize) (record.lastCardH - record.lastAvailH).coerceIn(0, record.reach) else 0
        val topRadiusPx = if (node.radiusTL > 0f || node.radiusTR > 0f) {
            maxOf(node.radiusTL, node.radiusTR) * density
        } else if (fullSize) {
            fullSizeCornerPx(20f * density, record.lastAvailH + record.reach - record.lastCardH)
        } else {
            20f * density
        }
        if (FULL_SIZE_SHEETS) card.raise(overlap, if (surfaceBg == Color.TRANSPARENT) node.bgColor else Color.TRANSPARENT)
        val bottomRadiusPx = if (spec.kind == 3) topRadiusPx else 0f
        if (backdrop != null) {
            val ground = scene.gradients.bottomColor(node.id, surfaceBg)
            card.syncGradient(node.takeIf { ground != Color.TRANSPARENT && scene.gradients.hasGradient(it.id) })
            if (ground != record.lastGround) {
                record.surfaceLuminance = if (ground == Color.TRANSPARENT) null else Color.luminance(ground)
                record.lastGround = ground
            }
            val narrow = record.lastCardW < record.lastAvailW
            var lightStatus = darkMode
            if (FULL_SIZE_SHEETS) {
                // The sheet has the icons once it is behind more than half of the status bar and hides more than it shows.
                val top = if (node.bgColor ushr 24 in 128..254) node.bgColor or Color.BLACK else surfaceBg
                val under = if (!narrow && overlap * 2 > record.reach) scene.gradients.topColor(node.id, top) else Color.TRANSPARENT
                if (under != Color.TRANSPARENT) lightStatus = needsLightIcons(Color.luminance(under))
                // The canvas would take the panel's scheme, also where the page is behind the icons.
                record.sheetCanvas?.let { scene.suitStatus(it, lightStatus.takeIf { fullSize }) }
            }
            val bars = sheetBars(
                record.barInsets, card.paddingBottom, record.surfaceLuminance,
                narrow, darkMode, backdrop.isAttachedToWindow, record.lastBars, lightStatus,
            )
            if (bars !== record.lastBars) {
                record.dialog.window?.let { backdrop.applySheetBars(it, bars) }
                record.lastBars = bars
            }
        }
        if (surfaceBg != record.lastSurfaceBg || topRadiusPx != record.lastTopRadius || bottomRadiusPx != record.lastBottomRadius) {
            card.background = GradientDrawable().apply {
                setColor(surfaceBg)
                cornerRadii = floatArrayOf(
                    topRadiusPx, topRadiusPx,
                    topRadiusPx, topRadiusPx,
                    bottomRadiusPx, bottomRadiusPx,
                    bottomRadiusPx, bottomRadiusPx,
                )
            }
            record.lastSurfaceBg = surfaceBg
            record.lastTopRadius = topRadiusPx
            record.lastBottomRadius = bottomRadiusPx
        }
    }

    private fun dismissProgrammatically(id: Int) {
        val held = presented.remove(id) ?: return
        if (!held.replacedByRecreation) {
            // If a lower dialog closes while a stacked child remains open, re-parent the child's
            // dismissal focus target so closing the child later still restores the original surface.
            for (other in presented.values) {
                if (other.restoreParentDialogId == id) {
                    other.restoreParentDialogId = held.restoreParentDialogId
                    other.restoreFieldFocus = held.restoreFieldFocus
                    other.restoreAxFocus = held.restoreAxFocus
                }
            }
        }
        held.programmaticDismiss = true
        detachBackHandler(held)
        held.sheetCard?.cancelDetentAnimation()
        // Synchronously destroy sheet native views before Dialog.dismiss() posts OnDismissListener,
        // ensuring ExactNativeInstance.destroy() precedes ExactModule.destroy() and sheet recreation.
        held.destroyNativeViews()
        if (held.dialog.isShowing) {
            // Android 10 and 11 leave the keyboard open. Without its window it cannot be closed any more.
            if (!held.replacedByRecreation) held.dialog.window?.let {
                activity.getSystemService(InputMethodManager::class.java)
                    ?.hideSoftInputFromWindow(it.decorView.windowToken, 0)
            }
            try {
                held.dialog.dismiss()
            } catch (_: Throwable) {
            }
        } else if (EXACT_NATIVE_VIEWS_ENABLED) {
            held.sheetFieldHost?.destroy()
            held.sheetCanvas?.destroyGestures()
        }
    }

    private fun dismissAll() {
        for (id in ArrayList(presented.keys)) {
            dismissProgrammatically(id)
        }
    }

    internal companion object {
        const val ENABLED: Boolean = true
        const val DIALOG_TAIL_MAGIC: Int = 0x45584447
        const val DESTRUCTIVE_ENABLED_COLOR: Int = 0xFFD32F2F.toInt()
        const val DESTRUCTIVE_DISABLED_COLOR: Int = 0x61D32F2F
        const val DEFAULT_SHEET_DIM: Float = 0.45f
        const val SHEET_CANCEL_SETTLE_MS: Long = 180L
        const val SHEET_COMMIT_SAFETY_TIMEOUT_MS: Long = 500L

        fun destructiveButtonColorStateList(): ColorStateList = ColorStateList(
            arrayOf(intArrayOf(-android.R.attr.state_enabled), IntArray(0)),
            intArrayOf(DESTRUCTIVE_DISABLED_COLOR, DESTRUCTIVE_ENABLED_COLOR),
        )

        fun decodeTail(buf: ByteBuffer): Pair<List<DialogSpec>, List<Int>>? =
            decodeDialogTail(buf, DIALOG_TAIL_MAGIC)
    }
}

/** An opened dialog starts in its first `autofocus` field, which can have mounted with the page. */
internal fun ExactFieldHost.autofocusDialog(dialogNodeId: Int) {
    if (bindings.isEmpty()) return
    val found = ArrayList<Int>(4)
    collectPromptFieldsInOrder(dialogNodeId, found, 0)
    val id = found.firstOrNull {
        val autofocus = scene.nodes.getValue(it).scrollFlags.toInt() and 16 != 0
        autofocus && bindings[it]?.run { !isDisabled && !isReadonly && !isAxHidden } == true
    } ?: return
    // Without touch Android focuses the first field of a new window, unless another has the focus already.
    if (isSurfaceActive()) bindings.getValue(id).view.requestFocus()
    autofocus(id)
}
