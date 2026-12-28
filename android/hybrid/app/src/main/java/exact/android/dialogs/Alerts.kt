package exact.android

import android.app.AlertDialog
import android.content.DialogInterface
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.ListView
import android.widget.TextView
import exact.android.ExactDialogHost.AlertActionSpec
import exact.android.ExactDialogHost.Companion.destructiveButtonColorStateList
import exact.android.ExactDialogHost.DialogSpec
import exact.android.ExactDialogHost.PresentedDialog
import exact.android.power.WINDOW_REQUESTS
import exact.android.power.secureNewWindow
import exact.android.ExactDialogHost.PreservedRestore
import kotlin.math.ceil
import kotlin.math.roundToInt

internal fun ExactDialogHost.presentAlert(spec: DialogSpec, darkMode: Boolean, preserved: PreservedRestore? = null) {
    val density = activity.resources.displayMetrics.density
    val theme = if (darkMode) {
        android.R.style.Theme_DeviceDefault_Dialog_Alert
    } else {
        android.R.style.Theme_DeviceDefault_Light_Dialog_Alert
    }
    val builder = AlertDialog.Builder(activity, theme)
    if (spec.title.isNotEmpty()) builder.setTitle(spec.title)
    // We intercept Back and outside-touch ourselves so `cancel` + `preventDefault()` never
    // auto-dismisses the Android dialog before Rust decides.
    builder.setCancelable(false)

    val useList = alertUsesList(spec)
    val hasPromptField = hasEditableDescendant(spec.node)
    var messageView: TextView? = null
    var adapter: AlertActionAdapter? = null
    var promptFieldFrame: FrameLayout? = null
    var promptFields: ExactFieldHost? = null
    var recordRef: PresentedDialog? = null

    if (useList || hasPromptField) {
        val container = LinearLayout(activity).apply {
            orientation = LinearLayout.VERTICAL
            val padH = (20 * density).roundToInt()
            val padTop = (8 * density).roundToInt()
            setPadding(padH, padTop, padH, padTop)
        }
        if (spec.message.isNotEmpty()) {
            val tv = TextView(activity).apply {
                text = spec.message
                textSize = 15f
                setPadding(0, 0, 0, (12 * density).roundToInt())
            }
            messageView = tv
            container.addView(
                tv,
                LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT,
                ),
            )
        }
        if (hasPromptField) {
            val fieldFrame = FrameLayout(activity)
            val fh = onCreateSheetFieldHost(fieldFrame, null) {
                activityActive && recordRef != null && presented[spec.node] === recordRef && isTopmostDialog(spec.node)
            }
            promptFieldFrame = fieldFrame
            promptFields = fh
            val hPx = ceil(fh.promptStackHeightDp(spec.node) * density)
                .toInt()
                .coerceIn((48 * density).roundToInt(), (240 * density).roundToInt())
            container.addView(
                fieldFrame,
                LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, hPx),
            )
        }
        if (useList) {
            adapter = AlertActionAdapter(activity, activity.packageName) { act ->
                recordRef?.let { chooseAlertAction(it, act) }
            }
            adapter.replaceAll(spec.actions)
            val listView = ListView(activity).apply {
                this.adapter = adapter
            }
            container.addView(
                listView,
                LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT,
                    ViewGroup.LayoutParams.WRAP_CONTENT,
                ),
            )
        }
        builder.setView(container)
    } else if (spec.message.isNotEmpty()) {
        builder.setMessage(spec.message)
    }

    if (!useList) {
        val (cancelAction, regular) = spec.buttons()
        // Pass null listeners to AlertDialog.Builder and bind non-dismissing click listeners
        // on `dialog.getButton(which)` after `show()` so Rust controls alert dismissal and a
        // stale/refused activation never closes the dialog or wipes prompt input.
        if (cancelAction != null) {
            builder.setNegativeButton(cancelAction.title, null)
        } else if (regular.isEmpty()) {
            // Without an action of its own the alert still needs a button that closes it.
            builder.setNegativeButton(android.R.string.ok, null)
        }
        regular.getOrNull(0)?.let { act ->
            builder.setPositiveButton(act.title, null)
        }
        regular.getOrNull(1)?.let { act ->
            builder.setNeutralButton(act.title, null)
        }
    }

    val restore = resolveRestoreTarget(preserved)
    val dialog = builder.create()
    dialog.setCanceledOnTouchOutside(false)
    val record = PresentedDialog(
        dialog = dialog,
        isAlert = true,
        spec = spec,
        hasPromptField = hasPromptField,
        sheetFieldHost = promptFields,
        promptFieldFrame = promptFieldFrame,
        alertMessageView = messageView,
        alertAdapter = adapter,
        restoreParentDialogId = restore.parentDialogId,
        restoreFieldFocus = restore.fieldFocus,
        restoreAxFocus = restore.axFocus,
    )
    recordRef = record
    // Return presses the first action that is not destructive (LLP 1115 D6).
    promptFields?.onPromptReturn = {
        chooseAlertAction(record, record.spec.actions.firstOrNull { it.style == 0 })
    }
    installAlertListeners(dialog, record)
    presented[spec.node] = record
    // AlertDialog checks for text editors once, when show installs the content. An inert field
    // has no editor yet, and the window would refuse the keyboard for good.
    promptFields?.syncPromptDialogFields(spec.node, darkMode)
    dialog.show()
    if (WINDOW_REQUESTS) dialog.context.secureNewWindow()
    if (hasPromptField) dialog.window?.clearFlags(WindowManager.LayoutParams.FLAG_ALT_FOCUSABLE_IM)
    installOutsideTouchInterceptor(dialog, record)
    if (!useList) bindAlertButtons(dialog, record)
    if (preserved != null && preserved.generation == spec.generation) {
        preserved.ownFieldFocus?.let { promptFields?.restoreFocusIfLive(it) }
    } else {
        promptFields?.autofocusDialog(spec.node)
    }
}

private fun ExactDialogHost.installAlertListeners(dialog: AlertDialog, record: PresentedDialog) {
    attachBackAndShowListeners(dialog, record)
    dialog.setOnCancelListener {
        if (!record.programmaticDismiss && presented[record.spec.node] === record) {
            dispatchDismissDialog(record.spec.node, record.spec.generation)
        }
    }
    dialog.setOnDismissListener {
        detachBackHandler(record)
        record.sheetFieldHost?.destroy()
        record.sheetCanvas?.destroyGestures()
        if (presented[record.spec.node] === record) {
            presented.remove(record.spec.node)
        }
        notifyAllSurfaceActivity()
        if (!record.replacedByRecreation) {
            restoreFocusAfterDismiss(record)
        }
    }
}

internal fun ExactDialogHost.updateAlert(record: PresentedDialog, spec: DialogSpec, darkMode: Boolean) {
    val dialog = record.dialog as AlertDialog
    dialog.setTitle(spec.title)
    if (record.alertMessageView != null) {
        record.alertMessageView.text = spec.message
        record.alertMessageView.visibility = if (spec.message.isNotEmpty()) View.VISIBLE else View.GONE
    } else if (spec.message.isNotEmpty()) {
        dialog.setMessage(spec.message)
    }
    record.sheetFieldHost?.let { fh ->
        fh.syncPromptDialogFields(spec.node, darkMode)
        record.promptFieldFrame?.let { frame ->
            val density = activity.resources.displayMetrics.density
            val hPx = ceil(fh.promptStackHeightDp(spec.node) * density)
                .toInt()
                .coerceIn((48 * density).roundToInt(), (240 * density).roundToInt())
            val lp = frame.layoutParams
            if (lp != null && lp.height != hPx) {
                lp.height = hPx
                frame.layoutParams = lp
            }
        }
    }
    if (record.alertAdapter != null) {
        record.alertAdapter.replaceAll(spec.actions)
        return
    }
    bindAlertButtons(dialog, record)
}

private fun DialogSpec.buttons(): Pair<AlertActionSpec?, List<AlertActionSpec>> {
    val cancel = actions.firstOrNull { it.style == 1 }
    return cancel to if (cancel == null) actions else actions - cancel
}

private fun ExactDialogHost.bindAlertButtons(dialog: AlertDialog, record: PresentedDialog) {
    val (cancelAction, regular) = record.spec.buttons()
    if (record.spec.actions.isEmpty()) {
        dialog.getButton(DialogInterface.BUTTON_NEGATIVE)?.setOnClickListener {
            dispatchDismissDialog(record.spec.node, record.spec.generation)
        }
    }
    bindAlertButton(dialog, record, DialogInterface.BUTTON_NEGATIVE, cancelAction)
    bindAlertButton(dialog, record, DialogInterface.BUTTON_POSITIVE, regular.getOrNull(0))
    bindAlertButton(dialog, record, DialogInterface.BUTTON_NEUTRAL, regular.getOrNull(1))
}

private fun ExactDialogHost.bindAlertButton(
    dialog: AlertDialog,
    record: PresentedDialog,
    which: Int,
    spec: AlertActionSpec?,
) {
    val btn = dialog.getButton(which) ?: return
    if (spec == null) return
    btn.isEnabled = spec.enabled
    btn.alpha = if (spec.enabled) 1f else 0.38f
    if (spec.style == 2) {
        btn.setTextColor(destructiveButtonColorStateList())
    }
    btn.setOnClickListener {
        chooseAlertAction(record, spec)
    }
    if (spec.testId.isNotEmpty()) {
        val tid = spec.testId
        btn.accessibilityDelegate = object : View.AccessibilityDelegate() {
            override fun onInitializeAccessibilityNodeInfo(
                host: View,
                info: android.view.accessibility.AccessibilityNodeInfo,
            ) {
                super.onInitializeAccessibilityNodeInfo(host, info)
                info.viewIdResourceName = "${activity.packageName}:id/$tid"
            }
        }
    } else {
        btn.accessibilityDelegate = null
    }
}
