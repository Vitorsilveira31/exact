package exact.modules.exact_notifications

import android.Manifest.permission.POST_NOTIFICATIONS
import android.app.Activity
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Intent
import android.net.Uri
import android.os.Build
import exact.android.ExactModuleContext

private const val CHANNEL = "default"

/** A channel in the app's `host.android.notificationChannels`. `sound` names a raw resource. */
internal class ReminderChannel(val id: String, val name: String, val importance: Int, val sound: String? = null)

/** Posts the reminders of one session. */
internal class ReminderProvider(private val declared: List<ReminderChannel> = emptyList()) : AutoCloseable {
    // Reminders without a destination leave the screen with the activity that posted them.
    private val undirected = HashSet<String>()
    private var owner: Activity? = null
    private var closed = false

    suspend fun scheduleLocal(
        context: ExactModuleContext,
        id: String,
        title: String,
        body: String?,
        tapUrl: String?,
        channelId: String?,
        requestPermission: Boolean?,
    ) {
        require(id.isNotBlank()) { "Use a reminder id that is not blank" }
        require(tapUrl?.startsWith("/") != false) { "Use a path of the app for tapUrl" }
        val channel = channelId ?: CHANNEL
        val own = declared.any { it.id == channel }
        require(own || channel == CHANNEL) { "Declare the channel $channel in app.json" }
        val activity = checkNotNull(context.androidContext) as Activity
        val manager = activity.getSystemService(NotificationManager::class.java)
        if (requestPermission == true && Build.VERSION.SDK_INT >= 33 && !manager.areNotificationsEnabled()) {
            // The host refuses a request that no press started.
            runCatching { context.requestPermission(POST_NOTIFICATIONS) }
        }
        // Android keeps the importance and the sound of a channel that exists.
        manager.createNotificationChannels(declared.map { it.build(activity) })
        if (!own) {
            val name = activity.applicationInfo.loadLabel(activity.packageManager)
            manager.createNotificationChannel(NotificationChannel(CHANNEL, name, NotificationManager.IMPORTANCE_DEFAULT))
        }
        // Android drops a post that the person turned off, without an error.
        check(manager.areNotificationsEnabled()) { "Allow notifications for this app in Settings" }
        check(manager.getNotificationChannel(channel).importance != NotificationManager.IMPORTANCE_NONE) {
            "Allow the channel $channel of this app in Settings"
        }
        val tag = "exact.reminder.$id"
        val post = Notification.Builder(activity, channel)
            .setSmallIcon(android.R.drawable.ic_popup_reminder)
            .setContentTitle(title)
            .setContentText(body)
            .setStyle(Notification.BigTextStyle().bigText(body))
            .setContentIntent(tap(activity, tag, tapUrl))
            .setAutoCancel(true)
            .build()
        synchronized(undirected) {
            check(!closed) { "The session has closed" }
            owner = activity
            if (tapUrl == null) undirected.add(tag) else undirected.remove(tag)
            manager.notify(tag, 0, post)
        }
    }

    private fun ReminderChannel.build(activity: Activity) = NotificationChannel(id, name, importance).also {
        if (sound != null) {
            it.setSound(Uri.parse("android.resource://${activity.packageName}/raw/$sound"), Notification.AUDIO_ATTRIBUTES_DEFAULT)
        }
    }

    /** A tap opens the running app or starts it. A path arrives as a link does. */
    private fun tap(activity: Activity, tag: String, path: String?): PendingIntent {
        val open = checkNotNull(activity.packageManager.getLaunchIntentForPackage(activity.packageName))
        if (path != null) open.setAction(Intent.ACTION_VIEW).setData(Uri.parse("https://localhost$path"))
        // Reach the open activity instead of starting a second one above it.
        open.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP)
        // Two reminders with one path keep their own pending intents.
        open.setIdentifier(tag)
        return PendingIntent.getActivity(activity, 0, open, PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE)
    }

    override fun close() {
        synchronized(undirected) {
            closed = true
            // The system can recreate an activity that has not finished.
            val activity = owner?.takeIf { it.isFinishing } ?: return
            val manager = activity.getSystemService(NotificationManager::class.java)
            for (tag in undirected) manager.cancel(tag, 0)
        }
    }
}
