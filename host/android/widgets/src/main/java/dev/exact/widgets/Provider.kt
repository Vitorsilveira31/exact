package dev.exact.widgets

import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProvider
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle

/**
 * One widget kind's provider (LLP 1126.003 D5). The app's build makes a stable UTF-8 hex subclass per kind
 * (`ExactWidget_<hex>`), since Android names a provider by its class, and records the kind in `dev.exact.widget.kind`
 * meta-data; the receivers run in the app's `:widgets` process. Every broadcast only enqueues work on [Widgets]' worker.
 */
open class Provider : AppWidgetProvider() {
    private fun kind(context: Context): String? = kindOf(context, javaClass.name)

    override fun onReceive(context: Context, intent: Intent) {
        if (Build.VERSION.SDK_INT < 31) return
        val kind = kind(context) ?: return
        when (intent.action) {
            ACTION_TICK -> Widgets.request(context, kind, refresh = false, ids = null, pending = goAsync())
            ACTION_FORCE_REFRESH -> {
                val ids = intent.getIntArrayExtra(AppWidgetManager.EXTRA_APPWIDGET_IDS)
                Widgets.request(context, kind, refresh = true, ids = ids, pending = goAsync())
            }
            ACTION_REFRESH_PREVIEWS -> Widgets.publishPreview(context, kind, pending = goAsync())
            Intent.ACTION_LOCALE_CHANGED,
            Intent.ACTION_TIME_CHANGED,
            Intent.ACTION_TIMEZONE_CHANGED,
            Intent.ACTION_MY_PACKAGE_REPLACED,
            -> {
                val upgraded = intent.action == Intent.ACTION_MY_PACKAGE_REPLACED
                val refreshPreview = intent.action == Intent.ACTION_LOCALE_CHANGED || upgraded
                Widgets.request(
                    context, kind, refresh = true, ids = null, pending = goAsync(),
                    publishPreview = refreshPreview, cleanupLegacy = upgraded,
                )
            }
            else -> super.onReceive(context, intent)
        }
    }

    override fun onEnabled(context: Context) {
        if (Build.VERSION.SDK_INT < 31) return
        kind(context)?.let { Widgets.publishPreview(context, it, pending = goAsync()) }
    }

    override fun onUpdate(context: Context, manager: AppWidgetManager, ids: IntArray) {
        if (Build.VERSION.SDK_INT < 31) return
        kind(context)?.let { Widgets.request(context, it, refresh = true, ids = ids, pending = goAsync()) }
    }

    /** A resize or host-category change renders from the kept timeline, with no refresh (D4). */
    override fun onAppWidgetOptionsChanged(context: Context, manager: AppWidgetManager, id: Int, options: Bundle) {
        if (Build.VERSION.SDK_INT < 31) return
        kind(context)?.let { Widgets.request(context, it, refresh = false, ids = intArrayOf(id), pending = goAsync()) }
    }

    override fun onDeleted(context: Context, ids: IntArray) {
        ids.forEach { Store.forget(context, it) }
    }

    override fun onDisabled(context: Context) {
        if (Build.VERSION.SDK_INT < 31) return
        kind(context)?.let { Widgets.disabled(context, it, pending = goAsync()) }
    }

    override fun onRestored(context: Context, old: IntArray, new: IntArray) {
        Store.move(context, old, new)
    }

    companion object {
        /** The provider's own alarm (D5): render, and refresh when due. */
        const val ACTION_TICK = "dev.exact.widgets.TICK"

        /** Interactive in-widget refresh action: force refresh for the target placement(s). */
        const val ACTION_FORCE_REFRESH = "dev.exact.widgets.FORCE_REFRESH"

        /** Ask `:widgets` to publish or update Android 15+ generated picker previews. */
        const val ACTION_REFRESH_PREVIEWS = "dev.exact.widgets.REFRESH_PREVIEWS"

        internal fun kindOf(context: Context, provider: String): String? = runCatching {
            context.packageManager.getReceiverInfo(ComponentName(context, provider), PackageManager.GET_META_DATA)
                .metaData?.getString("dev.exact.widget.kind")
        }.getOrNull()
    }
}
