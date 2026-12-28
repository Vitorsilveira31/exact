package android.appwidget

import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.widget.RemoteViews

abstract class AppWidgetProvider {
    class Result { fun finish() = Unit }
    fun goAsync() = Result()
    open fun onReceive(context: Context, intent: Intent) = Unit
}

class AppWidgetProviderInfo {
    lateinit var provider: ComponentName
    var targetCellWidth = 2
    var targetCellHeight = 2
    var generatedPreviewCategories = 0

    companion object { const val WIDGET_CATEGORY_HOME_SCREEN = 1 }
}

class AppWidgetManager(private val options: Bundle, private val ids: IntArray = intArrayOf()) {
    lateinit var shown: RemoteViews
    fun getAppWidgetIds(provider: ComponentName) = ids
    fun getAppWidgetOptions(id: Int) = options
    fun updateAppWidget(id: Int, views: RemoteViews) { shown = views }

    /** The launcher's list of widgets. */
    var providers = emptyList<AppWidgetProviderInfo>()
    var takes = true
    var refuses = 0
    val previews = ArrayList<Pair<ComponentName, RemoteViews>>()
    fun getInstalledProvidersForPackage(name: String, user: Any?) = providers
    fun setWidgetPreview(provider: ComponentName, categories: Int, views: RemoteViews): Boolean {
        if (refuses-- > 0) throw RuntimeException("The transaction is too large")
        if (!takes) return false
        previews.add(provider to views)
        providers.first { it.provider === provider }.generatedPreviewCategories = categories
        return true
    }

    companion object {
        const val OPTION_APPWIDGET_SIZES = "appWidgetSizes"
        const val OPTION_APPWIDGET_MIN_WIDTH = "appWidgetMinWidth"
        const val OPTION_APPWIDGET_MAX_HEIGHT = "appWidgetMaxHeight"
        const val ACTION_APPWIDGET_DELETED = "android.appwidget.action.APPWIDGET_DELETED"
        const val ACTION_APPWIDGET_RESTORED = "android.appwidget.action.APPWIDGET_RESTORED"
        const val EXTRA_APPWIDGET_ID = "appWidgetId"
        const val EXTRA_APPWIDGET_IDS = "appWidgetIds"
        const val EXTRA_APPWIDGET_OLD_IDS = "appWidgetOldIds"
        @JvmStatic fun getInstance(context: Context) = context.home
    }
}
