package exact.android

import android.app.Activity
import android.app.DatePickerDialog
import android.app.Dialog
import android.content.Context
import android.content.res.Configuration
import android.os.Bundle
import android.text.format.DateFormat
import android.view.ContextThemeWrapper
import exact.android.power.WINDOW_REQUESTS
import exact.android.power.secureNewWindow
import java.nio.ByteBuffer
import java.time.DateTimeException
import java.time.LocalDate
import java.time.ZoneId
import java.time.format.DateTimeFormatter
import java.time.format.FormatStyle
import java.util.Locale

internal const val DATE_PICKERS = true

/** A date or time that a button names, and the system dialog that replaces it. */
internal interface Picker {
    fun caption(locale: Locale, clock24: Boolean): String?

    /** The first dialog. It can put another in its place with [show], and [commit] sends the value. */
    fun dialog(context: Context, theme: Int, show: (() -> Dialog) -> Unit, commit: (String) -> Unit): Dialog
}

private fun SceneNode.pickerLocale(): Locale =
    if (TEXT_LANGUAGE && language.isNotEmpty()) Locale.forLanguageTag(language) else Locale.getDefault()

// Only products with date or time inputs add this state to the scene.
open class ExactPickerHost {
    internal val pickers = HashMap<Int, Picker>()
    internal var activePicker: PickerRequest? = null
    internal var clock24 = false
    internal var captionLocale: Locale? = null
    internal var orientation = 0

    internal fun clearPickers(hardReset: Boolean) {
        if (hardReset) dismissPicker()
        pickers.clear()
    }
    internal fun removePicker(id: Int) { pickers.remove(id) }

    internal fun readPicker(node: SceneNode, buf: ByteBuffer, timed: Boolean) {
        check(node.kind == KIND_BUTTON)
        fun bound() = buf.int.takeUnless { it == Int.MIN_VALUE }?.let { LocalDate.ofEpochDay(it.toLong()) }
        val picker = if (TIME_PICKERS && timed) readTime(node, buf) else PickerValue(node.text, bound(), bound())
        pickers[node.id] = picker
        node.text = picker.caption(node.pickerLocale(), clock24) ?: node.placeholder.ifEmpty { "—" }
        if (node.label.isNotEmpty()) node.label = "${node.label}, ${node.text}"
    }

    internal fun dismissPicker() {
        val current = activePicker ?: return
        activePicker = null
        current.dismiss?.invoke()
    }

    internal fun reconcilePicker() {
        if (activePicker?.live?.invoke() == false) dismissPicker()
    }
}

internal fun ExactActivity.namePickers() {
    if (!scene.followReader(this)) return
    canvasView.invalidate()
    dialogHost.invalidateCanvases()
}

/** Name the buttons again after the reader changes the language, or the 12 or 24 hour clock. */
internal fun SceneState.followReader(context: Context): Boolean {
    val locale = Locale.getDefault()
    val hours = TIME_PICKERS && DateFormat.is24HourFormat(context)
    if (locale == captionLocale && hours == clock24) return false
    captionLocale = locale
    clock24 = hours
    var changed = false
    for ((id, picker) in pickers) {
        val node = nodes[id] ?: continue
        val old = node.text
        val text = picker.caption(node.pickerLocale(), hours)?.takeIf { it != old } ?: continue
        node.text = text
        if (node.label.isNotEmpty()) node.label = node.label.removeSuffix(old) + text
        markEnclosingRowDirty(id)
        changed = true
    }
    return changed
}

internal data class PickerValue(val raw: String, val min: LocalDate?, val max: LocalDate?) : Picker {
    // Match the engine's rule for a maximum earlier than the minimum.
    private val upper = max?.takeIf { min == null || it >= min }
    private val parsed = try {
        if (raw.length == 10) LocalDate.parse(raw).takeIf { it.year > 0 } else null
    } catch (_: DateTimeException) {
        null
    }

    fun day(today: LocalDate): LocalDate = (parsed ?: today).coerceIn(min, upper)

    // A changed bound constrains the dialog, but only a commit changes the caption.
    override fun caption(locale: Locale, clock24: Boolean): String? = parsed?.let {
        DateTimeFormatter.ofLocalizedDate(FormatStyle.MEDIUM).withLocale(locale).format(it)
    }

    fun dateResult(year: Int, month: Int, day: Int): String? {
        val value = try {
            LocalDate.of(year, month + 1, day)
        } catch (_: DateTimeException) {
            return null
        }
        return value.takeIf { it.year in 1..9999 && it == it.coerceIn(min, upper) }?.toString()
    }

    override fun dialog(context: Context, theme: Int, show: (() -> Dialog) -> Unit, commit: (String) -> Unit) =
        dateDialog(context, theme, commit)

    fun dateDialog(context: Context, theme: Int, commit: (String) -> Unit): DatePickerDialog {
        val start = day(LocalDate.now())
        val dialog = DatePickerDialog(
            context, theme, { _, y, m, d -> dateResult(y, m, d)?.let(commit) },
            start.year, start.monthValue - 1, start.dayOfMonth,
        )
        val picker = dialog.datePicker
        val zone = ZoneId.systemDefault()
        // Expand the platform range before narrowing either end. Bounds are local days.
        val first = (min ?: start).atStartOfDay(zone).toInstant().toEpochMilli()
        val last = (upper ?: start).atStartOfDay(zone).toInstant().toEpochMilli()
        if (first < picker.minDate) picker.minDate = first
        if (upper != null || last > picker.maxDate) picker.maxDate = last
        if (min != null) picker.minDate = first
        dialog.updateDate(start.year, start.monthValue - 1, start.dayOfMonth)
        return dialog
    }
}

internal class PickerRequest(val value: Picker, val live: () -> Boolean) {
    var dismiss: (() -> Unit)? = null
    var turn: (() -> Unit)? = null
}

internal fun SceneState.beginPicker(id: Int, gen: Int): PickerRequest? {
    val value = pickers[id] ?: return null
    val sceneGeneration = generation
    val language = if (TEXT_LANGUAGE) nodes[id]?.language else null
    val request = PickerRequest(value) {
        val node = nodes[id]
        generation == sceneGeneration && node != null && node.generation == gen &&
            (!TEXT_LANGUAGE || node.language == language) &&
            !node.isDisabled && !node.isFieldReadonly && node.isPressable && !node.isPointerNone &&
            !isHiddenByCoverOrInert(id) && pickers[id] == value
    }
    if (!request.live()) return null
    dismissPicker()
    activePicker = request
    return request
}

/** Show the dialog that [make] returns in place of any earlier one of this request, with the [state] of that one. */
internal fun SceneState.present(request: PickerRequest, make: () -> Dialog, state: Bundle? = null) {
    if (activePicker !== request || !request.live()) return
    val dialog = make()
    val dismiss: () -> Unit = dialog::dismiss
    request.dismiss = dismiss
    dialog.setOnDismissListener {
        if (activePicker === request && request.dismiss === dismiss) activePicker = null
    }
    request.turn = {
        present(request, make, dialog.onSaveInstanceState())
        dialog.dismiss()
    }
    // Restoring the state of an open dialog shows it.
    if (state == null) dialog.show() else dialog.onRestoreInstanceState(state)
    if (WINDOW_REQUESTS) dialog.context.secureNewWindow()
    // The calendar header starts in the process locale. Its view joins the dialog on show.
    if (TEXT_LANGUAGE) {
        val configuration = dialog.context.resources.configuration
        if (configuration.locales[0] != Locale.getDefault()) {
            dialog.window?.decorView?.dispatchConfigurationChanged(configuration)
        }
    }
}

/** An open dialog keeps the layout it was made with, and in a window of another shape its buttons can be cut off. */
internal fun SceneState.turnPicker(context: Context) {
    val now = context.resources.configuration.orientation
    if (now != orientation) activePicker?.turn?.invoke()
    orientation = now
}

internal fun SceneState.isPicker(id: Int) = id in pickers

internal fun SceneState.showPicker(
    activity: Activity,
    id: Int,
    generation: Int,
    dark: Boolean,
    commit: (String) -> Unit,
): Boolean {
    val request = beginPicker(id, generation) ?: return id in pickers
    val theme = if (dark) {
        android.R.style.Theme_DeviceDefault_Dialog_Alert
    } else {
        android.R.style.Theme_DeviceDefault_Light_Dialog_Alert
    }
    val show = { make: () -> Dialog -> present(request, make) }
    val send = { value: String ->
        if (activePicker === request && request.live() && !activity.isDestroyed && !activity.isFinishing) {
            activePicker = null
            commit(value)
        }
    }
    orientation = activity.resources.configuration.orientation
    val locale = nodes.getValue(id).pickerLocale()
    val context = if (TEXT_LANGUAGE && locale != activity.resources.configuration.locales[0]) {
        ContextThemeWrapper(activity, theme).apply {
            applyOverrideConfiguration(Configuration().apply { setLocale(locale) })
        }
    } else activity
    show { request.value.dialog(context, theme, show, send) }
    return true
}
