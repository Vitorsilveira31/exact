package exact.android

import android.appwidget.AppWidgetManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import java.io.File
import java.io.IOException
import org.json.JSONArray
import org.json.JSONException

/** Something to choose: a fixed value of app.json, or a row of the app. */
internal data class WidgetRow(
    val id: String, val title: String, val description: String? = null, val within: String? = null,
)

/**
 * One parameter of a `configuration`: a menu with its `default`, or the rows that the app saved for
 * the kind `entity`. `row` names one row, and `within` the parameter whose row they belong to.
 */
internal class WidgetParameter(
    val name: String, val title: String, val values: List<WidgetRow> = emptyList(), val default: String = "",
    val entity: String? = null, val row: String = "", val within: String? = null,
)

internal class WidgetConfiguration(val kind: String, val title: String, val parameters: List<WidgetParameter>)

/** What the component reads. `gone` says that the app has no longer a row that the person chose. */
internal class WidgetSelection(val values: Map<String, String>, val gone: Boolean) {
    /** The names and values as `restore_choices` in `plan/observe/src/widgets.rs` takes them. */
    val text get() = values.flatMap { listOf(it.key, it.value) }.joinToString("\u0000")
}

/** The choices of one widget, which has the number `id` on this device. */
private fun choicesFile(context: Context, kind: String, id: Int) = widgetFile(context, "$kind.choices/$id")

internal fun File.textOrNull() = try {
    if (exists()) readText() else null
} catch (_: IOException) {
    null
}

/** What the person chose for a widget, by the names of the parameters. */
internal fun savedChoices(context: Context, kind: String, id: Int): Map<String, String> =
    choices(choicesFile(context, kind, id).textOrNull().orEmpty())

private fun choices(text: String) =
    text.split('\u0000').chunked(2).filter { it.size == 2 }.associate { (name, value) -> name to value }

internal fun saveChoices(context: Context, kind: String, id: Int, choices: Map<String, String>) =
    replaceFile(choicesFile(context, kind, id), WidgetSelection(choices, false).text)

/** The rows that the app last saved for a kind of `intents.entities`, or null before the first ones. */
internal fun savedRows(context: Context, entity: String): List<WidgetRow>? {
    val text = widgetFile(context, "$entity.rows").textOrNull() ?: return null
    return try {
        val rows = JSONArray(text)
        List(rows.length()) { rows.getJSONObject(it) }.map { row ->
            fun part(name: String) = if (row.has(name)) row.getString(name) else null
            WidgetRow(row.getString("id"), row.getString("title"), part("description"), part("within"))
        }
    } catch (_: JSONException) {
        null
    }
}

/**
 * The choices that hold now. The file keeps a row that is gone, because the app can have it again
 * after the next sign-in. A row that moved out of the chosen one, and what is within it, is none.
 */
internal fun WidgetConfiguration.selection(context: Context, id: Int): WidgetSelection {
    val saved = savedChoices(context, kind, id)
    val kept = LinkedHashMap<String, String>()
    var gone = false
    for (parameter in parameters) {
        val value = saved[parameter.name] ?: continue
        if (parameter.entity == null) {
            if (parameter.values.any { it.id == value }) kept[parameter.name] = value
            continue
        }
        val rows = savedRows(context, parameter.entity)
        val row = rows?.find { it.id == value }
        if (rows != null && row == null) gone = true
        val outer = parameter.within?.takeIf(saved::containsKey)
        val placed = outer == null || outer in kept && (row?.within == null || row.within == kept[outer])
        if (placed && (rows == null || row != null)) kept[parameter.name] = value
    }
    return WidgetSelection(kept, gone)
}

/**
 * The choices go with their widget, and follow it when a restored device gives it another number. A
 * widget that the app offered has them from `PinWidget.kt` of `@exact/device`.
 */
internal fun followWidgets(context: Context, kind: String, intent: Intent) {
    if (WIDGET_PINS && intent.action == "exact.android.WIDGET_ADDED") {
        val id = intent.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, 0)
        // A launcher can leave the number out.
        if (id != 0 && saveChoices(context, kind, id, choices(intent.getStringExtra("choices").orEmpty()))) {
            context.sendBroadcast(Intent(CHOSEN).setPackage(context.packageName))
        }
    }
    when (intent.action) {
        AppWidgetManager.ACTION_APPWIDGET_DELETED ->
            choicesFile(context, kind, intent.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, 0)).delete()
        AppWidgetManager.ACTION_APPWIDGET_RESTORED -> {
            fun files(ids: String) = intent.getIntArrayExtra(ids).orEmpty().map { choicesFile(context, kind, it) }
            val old = files(AppWidgetManager.EXTRA_APPWIDGET_OLD_IDS)
            // A new number can be the old one of another widget.
            val texts = old.map { file -> file.textOrNull().also { file.delete() } }
            files(AppWidgetManager.EXTRA_APPWIDGET_IDS).zip(texts) { file, text -> if (text != null) replaceFile(file, text) }
        }
    }
}

private const val CHOSEN = "exact.android.WIDGET_CHOSEN"

/**
 * Calls [read] when the choices of an offer are stored. The app can be in front before that, and has
 * then read the new widget without them. The app unregisters what this gives.
 */
internal fun followOffers(context: Context, read: () -> Unit): BroadcastReceiver? {
    if (!WIDGET_PINS || placedWidgets.isEmpty()) return null
    val receiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) = read()
    }
    if (Build.VERSION.SDK_INT >= 33) {
        context.registerReceiver(receiver, IntentFilter(CHOSEN), Context.RECEIVER_NOT_EXPORTED)
    } else {
        // Another app can only make this one read its widgets again.
        @Suppress("UnspecifiedRegisterReceiverFlag")
        context.registerReceiver(receiver, IntentFilter(CHOSEN))
    }
    return receiver
}

private fun IntArray?.orEmpty() = this ?: IntArray(0)
