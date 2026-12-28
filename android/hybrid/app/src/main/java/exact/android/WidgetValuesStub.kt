@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

import android.content.Context

internal const val WIDGET_VALUES = false
internal typealias WidgetSlot = Any

internal inline fun saveWidgetValues(context: Context, handle: Long) {}

internal inline fun readPlacedWidgets(context: Context, handle: Long, now: Long) = false

internal inline fun widgetHost(activity: Context, read: () -> Unit): WidgetSlot? = null

internal inline fun WidgetSlot.listenForOffers() {}
internal inline fun WidgetSlot.refreshWidgets() {}
internal inline fun WidgetSlot.retireWidgets() {}
