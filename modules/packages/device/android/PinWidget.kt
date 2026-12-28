package exact.modules.exact_device

import android.app.Activity
import android.app.Application
import android.app.PendingIntent
import android.appwidget.AppWidgetManager
import android.content.BroadcastReceiver
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import android.os.Bundle
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext
import exact.android.ExactTicket
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlin.coroutines.suspendCoroutine

/** How long the launcher can take to report the widget after the app is in front again. */
private const val REPORT_MS = 1000.0

/** Says that the launcher has added a widget. The widget's receiver sends it when it has stored the choices. */
private const val CHOSEN = "exact.android.WIDGET_CHOSEN"

/**
 * Asks the launcher to offer the widget of `kind`, and says whether it can. Runs on the main thread,
 * and the host lets one offer hold the screen. Android does not say that a person closed the offer:
 * the app is then in front again, and has no more widgets than before.
 */
internal suspend fun requestPinWidget(context: ExactModuleContext, kind: String, configuration: List<WidgetChoice>?): Boolean {
    val text = configuration?.flatMap { listOf(it.name, it.value) }
    // It separates the choices in the text that the widget's receiver stores.
    if (text?.any { '\u0000' in it } == true) {
        throw ExactCallFailure("InvalidArgument", "The name or value of a choice contains a NUL character.")
    }
    val activity = checkNotNull(context.androidContext) as Activity
    val manager = activity.getSystemService(AppWidgetManager::class.java)
    // The app has its widgets from Android 12.
    if (Build.VERSION.SDK_INT < 31 || manager?.isRequestPinAppWidgetSupported != true) return false
    val name = kind.encodeToByteArray().joinToString("") { "%02x".format(it) }
    val widget = ComponentName(activity, "exact.android.ExactWidget_$name")
    val before = manager.getAppWidgetIds(widget).toSet()
    val added = if (text == null) {
        PendingIntent.getBroadcast(activity, 0, Intent(CHOSEN).setPackage(activity.packageName), PendingIntent.FLAG_IMMUTABLE)
    } else {
        // The widget's own receiver stores the choices, also when the app is gone by then.
        val choices = text.joinToString("\u0000")
        // Without the identifier the next offer would replace the choices of one that is not reported yet.
        val store = Intent("exact.android.WIDGET_ADDED").setComponent(widget).setIdentifier(choices).putExtra("choices", choices)
        // The launcher's answer adds the number of the widget.
        PendingIntent.getBroadcast(activity, 0, store, PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_MUTABLE)
    }
    return suspendCoroutine { reply ->
        val offer = Offer(activity, context, { manager.getAppWidgetIds(widget).any { it !in before } }) { placed ->
            if (placed) reply.resume(true)
            else reply.resumeWithException(ExactCallFailure("Cancelled", "No widget was added."))
        }
        try {
            if (!manager.requestPinAppWidget(widget, null, added) && offer.stop()) reply.resume(false)
        } catch (error: RuntimeException) {
            if (offer.stop()) reply.resumeWithException(error)
        }
    }
}

/**
 * Runs [then] once: with true when [placed] finds the widget, and with false when [activity] has been
 * in front again for [REPORT_MS] without it. The launcher's report can come before or after the return.
 */
private class Offer(
    private val activity: Activity,
    private val context: ExactModuleContext,
    private val placed: () -> Boolean,
    private val then: (Boolean) -> Unit,
) : BroadcastReceiver(), Application.ActivityLifecycleCallbacks {
    private var covered = false
    private var open = true
    private var wait: ExactTicket? = null

    init {
        activity.application.registerActivityLifecycleCallbacks(this)
        if (Build.VERSION.SDK_INT >= 33) {
            activity.registerReceiver(this, IntentFilter(CHOSEN), Context.RECEIVER_NOT_EXPORTED)
        } else {
            // Another app can only make this one count its widgets again.
            @Suppress("UnspecifiedRegisterReceiverFlag")
            activity.registerReceiver(this, IntentFilter(CHOSEN))
        }
        context.onStop { stop() }
    }

    /** Whether nothing stopped it before. */
    fun stop(): Boolean {
        if (!open) return false
        open = false
        wait?.stop()
        activity.application.unregisterActivityLifecycleCallbacks(this)
        activity.unregisterReceiver(this)
        return true
    }

    private fun look(last: Boolean) {
        val found = placed()
        if ((found || last) && stop()) then(found)
    }

    override fun onReceive(context: Context, intent: Intent) {
        if (open) look(last = false)
    }

    override fun onActivityPaused(paused: Activity) {
        if (paused !== activity) return
        covered = true
        wait?.stop()
    }

    override fun onActivityResumed(resumed: Activity) {
        if (resumed !== activity || !covered) return
        look(last = false)
        if (open) wait = context.after(REPORT_MS) { look(last = true) }
    }

    override fun onActivityCreated(activity: Activity, state: Bundle?) = Unit
    override fun onActivityStarted(activity: Activity) = Unit
    override fun onActivityStopped(activity: Activity) = Unit
    override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) = Unit
    override fun onActivityDestroyed(activity: Activity) = Unit
}
