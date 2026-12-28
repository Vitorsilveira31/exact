package exact.android

import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProviderInfo
import android.content.BroadcastReceiver
import android.content.ComponentName
import android.content.Context
import android.os.Build
import android.util.Log
import android.util.SizeF
import android.widget.RemoteViews

/** The widths and the heights of a launcher's cell, in dp. A preview has the largest box that fits. */
private val CELL_WIDTHS = listOf(64f, 78f, 92f)
private val CELL_HEIGHTS = listOf(76f, 92f, 108f)

internal typealias WidgetSlot = WidgetFront

internal fun widgetHost(activity: Context, read: () -> Unit) = WidgetFront(activity, read)

/** What an app with widgets does for them when it comes to the front. On the main thread. */
internal class WidgetFront(
    private val activity: Context,
    private val read: () -> Unit,
    private val draw: (Context, again: () -> Unit) -> Unit = { app, again ->
        Thread({ if (!drawPreviews(app)) again() }, "ExactWidgetPreviews").apply { priority = Thread.MIN_PRIORITY }.start()
    },
) {
    private var offers: BroadcastReceiver? = null
    /** The look of the previews that Android has or is getting. */
    @Volatile private var asked: String? = null

    fun listenForOffers() {
        offers = followOffers(activity, read)
    }

    fun refreshWidgets() {
        read()
        if (Build.VERSION.SDK_INT < 35) return
        val look = look(activity)
        if (look == asked) return
        asked = look
        draw(activity.applicationContext) { asked = null }
    }

    fun retireWidgets() {
        offers?.let(activity::unregisterReceiver)
    }
}

/** What changes the drawing while the app runs. */
private fun look(context: Context) =
    "${context.resources.displayMetrics.densityDpi} ${context.resources.configuration.fontScale}"

/**
 * Shows each widget in the launcher's list as the app draws it, with the values of `preview`
 * (LLP 1126.000 D16). Android has this from version 15, and limits how often an app does it:
 * https://developer.android.com/develop/ui/views/appwidgets/enhance#generated-previews
 *
 * False when that limit is reached, so that the app asks again. A widget that Android refuses with an
 * exception keeps its title. Another activity can draw at the same time, and one of them then finds
 * the drawings of the other.
 */
@Synchronized
internal fun drawPreviews(
    context: Context,
    draw: (String, String, ComponentName, List<SizeF>) -> RemoteViews? = { kind, slug, provider, sizes ->
        WidgetViews(context, kind, slug, provider).preview(sizes)
    },
): Boolean {
    val home = AppWidgetProviderInfo.WIDGET_CATEGORY_HOME_SCREEN
    val manager = AppWidgetManager.getInstance(context)
    var taken = true
    allowed {
        val look = "${context.packageManager.getPackageInfo(context.packageName, 0).lastUpdateTime} ${look(context)}"
        for (info in manager.getInstalledProvidersForPackage(context.packageName, null)) allowed {
            val (kind, slug) = listedWidgets.find { info.provider.className == "exact.android.ExactWidget_${it.second}" } ?: return@allowed
            val drawn = widgetFile(context, "$kind.preview")
            // Android can lose a preview when the device starts.
            if (info.generatedPreviewCategories and home != 0 && drawn.textOrNull() == look) return@allowed
            val sizes = CELL_WIDTHS.flatMap { width -> CELL_HEIGHTS.map { SizeF(width * info.targetCellWidth, it * info.targetCellHeight) } }
            val views = draw(kind, slug, info.provider, sizes) ?: return@allowed
            if (manager.setWidgetPreview(info.provider, home, views)) replaceFile(drawn, look) else taken = false
        }
    }
    return taken
}

/** The system refuses a call with a `RuntimeException`, as when the drawing is too large for one transaction. */
private inline fun allowed(call: () -> Unit) = try {
    call()
} catch (error: RuntimeException) {
    Log.w("Exact", "The launcher's list keeps the title of a widget: $error")
    Unit
}
