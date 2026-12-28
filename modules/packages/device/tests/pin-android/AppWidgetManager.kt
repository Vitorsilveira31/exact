package android.appwidget

import android.app.PendingIntent
import android.content.ComponentName
import android.os.Bundle

/** The home screen. A test says what it can do, and which widgets it has. */
class AppWidgetManager {
    var isRequestPinAppWidgetSupported = true
    var takes = true
    var widgets = intArrayOf(4)
    var offered: Pair<ComponentName, PendingIntent?>? = null

    fun getAppWidgetIds(provider: ComponentName) = widgets
    fun requestPinAppWidget(provider: ComponentName, extras: Bundle?, added: PendingIntent?): Boolean {
        if (takes) offered = provider to added
        return takes
    }
}
