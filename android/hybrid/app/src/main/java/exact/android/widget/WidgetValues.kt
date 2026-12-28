package exact.android

import android.appwidget.AppWidgetManager
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.os.Build
import android.os.Bundle
import android.util.Log
import java.io.File
import java.io.IOException

internal const val WIDGET_VALUES = true

/** A file that the app saved for its widgets. */
internal fun widgetFile(context: Context, name: String) = File(context.filesDir, "exact-widgets/$name")

/** Writes a file at once, so that no widget reads a part of it. */
internal fun replaceFile(file: File, text: String): Boolean = try {
    file.parentFile!!.mkdirs()
    val fresh = File(file.path + ".new")
    fresh.writeText(text)
    if (!fresh.renameTo(file)) throw IOException("cannot replace $file")
    true
} catch (error: IOException) {
    Log.w("Exact", "${file.name} was not saved: ${error.message}")
    false
}

internal object WidgetValuesNative {
    /** The text to save for the value in `names`, `long` when it is too long, or null when it is not ready. */
    @JvmStatic external fun read(handle: Long, names: String): String?

    /** Answers `placedWidgets(kind=…)`, and says whether the session has something to take. */
    @JvmStatic external fun placed(handle: Long, now: Long, kind: String, readAt: Double, names: String, values: String): Boolean
}

private fun works(handle: Long) = handle != 0L && Build.VERSION.SDK_INT >= Build.VERSION_CODES.S

/**
 * Saves what the widgets show and offer. The home screen is behind the app, so the values wait
 * until the app leaves the front. Runs on the owner, after each turn there.
 */
internal fun saveWidgetValues(
    context: Context, handle: Long, read: (Long, String) -> String? = WidgetValuesNative::read,
) {
    if (!works(handle)) return
    val changed = LinkedHashSet<String>()
    for ((name, names, providers) in widgetFiles) {
        val values = read(handle, names) ?: continue
        if (values == "long") {
            Log.w("Exact", "$name keeps its last values: it takes 256 KiB, and 100 dated entries.")
            continue
        }
        val file = widgetFile(context, name)
        try {
            if (file.exists() && file.readText() == values) continue
        } catch (_: IOException) {
            // The next line replaces it.
        }
        if (replaceFile(file, values)) changed += providers
    }
    // A widget draws after both its values and its rows are there.
    for (provider in changed) context.sendBroadcast(Intent().setComponent(ComponentName(context, provider)))
}

/** The family of the widget's box in portrait, whose two rows of cells are about 220 dp high. */
private fun family(options: Bundle) = when {
    options.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH, 0) < NARROW -> "systemSmall"
    options.getInt(AppWidgetManager.OPTION_APPWIDGET_MAX_HEIGHT, 0) < 300 -> "systemMedium"
    else -> "systemLarge"
}

/**
 * Tells the app which widgets a person placed, and whether the session has something to take
 * (LLP 1126.000 D15). They change on the home screen, so the app reads them each time that it
 * comes to the front. Runs on the owner.
 */
internal fun readPlacedWidgets(
    context: Context, handle: Long, now: Long,
    answer: (Long, Long, String, Double, String, String) -> Boolean = WidgetValuesNative::placed,
): Boolean {
    if (!WIDGET_CHOICES || placedWidgets.isEmpty() || !works(handle)) return false
    val manager = AppWidgetManager.getInstance(context)
    var changed = false
    for (provider in placedWidgets) {
        val configuration = widgetConfigurations.getValue(provider)
        val placed = manager.getAppWidgetIds(ComponentName(context, provider)).map { id ->
            val chosen = configuration.selection(context, id).values
            listOf(family(manager.getAppWidgetOptions(id))) + configuration.parameters.map { chosen[it.name] ?: it.default }
        }
        val names = listOf("family") + configuration.parameters.map { it.name }
        val values = placed.distinct().flatten()
        val at = System.currentTimeMillis().toDouble()
        changed = answer(handle, now, configuration.kind, at, names.joinToString("\u0000"), values.joinToString("\u0000")) || changed
    }
    return changed
}
