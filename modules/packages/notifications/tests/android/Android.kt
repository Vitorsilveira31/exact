package android.app

import android.content.Context
import android.content.Intent
import android.net.Uri

class Activity : Context() {
    val isDestroyed = false
    var isFinishing = false
    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected dialog")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")
}

class NotificationChannel(val id: String, var name: CharSequence, var importance: Int) {
    var sound: Uri? = null
    fun setSound(sound: Uri?, use: Any?) { this.sound = sound }
}

class StatusBarNotification(val tag: String, val id: Int, val notification: Notification)

/**
 * Like the platform, `notify` drops a post without an error, a channel that exists takes only a new name, and a
 * summary takes its group with it.
 */
class NotificationManager {
    companion object {
        const val IMPORTANCE_NONE = 0
        const val IMPORTANCE_DEFAULT = 3
    }

    var enabled = true
    val channels = mutableMapOf<String, NotificationChannel>()
    /** By tag, and by tag and id for an id that is not zero. */
    val shown = mutableMapOf<String, Notification>()
    private fun key(tag: String, id: Int) = if (id == 0) tag else "$tag $id"
    fun areNotificationsEnabled() = enabled
    val notificationChannels get() = channels.values.toList()
    fun createNotificationChannel(made: NotificationChannel) { channels.getOrPut(made.id) { made }.name = made.name }
    fun createNotificationChannels(made: List<NotificationChannel>) = made.forEach(::createNotificationChannel)
    fun getNotificationChannel(id: String) = channels.getValue(id)
    fun notify(tag: String, id: Int, post: Notification) {
        if (enabled && getNotificationChannel(post.channel).importance != IMPORTANCE_NONE) shown[key(tag, id)] = post
    }
    fun cancel(tag: String, id: Int) {
        val gone = shown.remove(key(tag, id)) ?: return
        if (gone.isSummary) shown.values.removeAll { it.group == gone.group }
    }
    val activeNotifications get() = shown.map { (key, post) ->
        StatusBarNotification(key.substringBefore(' '), key.substringAfter(' ', "0").toInt(), post)
    }.toTypedArray()
}

class Notification {
    companion object {
        val AUDIO_ATTRIBUTES_DEFAULT = Any()
        const val GROUP_ALERT_ALL = 0
        const val GROUP_ALERT_CHILDREN = 2
    }

    lateinit var channel: String
    lateinit var tap: PendingIntent
    var icon = 0
    var title: CharSequence? = null
    var body: CharSequence? = null
    var large: CharSequence? = null
    var leavesOnTap = false
    var group: String? = null
    var isSummary = false
    var alerts = GROUP_ALERT_ALL

    class BigTextStyle {
        var text: CharSequence? = null
        fun bigText(text: CharSequence?) = apply { this.text = text }
    }

    class Builder(context: Context, channel: String) {
        private val made = Notification().also { it.channel = channel }
        fun setSmallIcon(icon: Int) = apply { made.icon = icon }
        fun setContentTitle(text: CharSequence?) = apply { made.title = text }
        fun setContentText(text: CharSequence?) = apply { made.body = text }
        fun setStyle(style: BigTextStyle) = apply { made.large = style.text }
        fun setContentIntent(tap: PendingIntent) = apply { made.tap = tap }
        fun setAutoCancel(leaves: Boolean) = apply { made.leavesOnTap = leaves }
        fun setGroup(key: String?) = apply { made.group = key }
        fun setGroupSummary(stands: Boolean) = apply { made.isSummary = stands }
        fun setGroupAlertBehavior(alerts: Int) = apply { made.alerts = alerts }
        fun build() = made
    }
}

/** Holds one alarm, as the platform does for one pending intent. The test decides when it goes off. */
class AlarmManager {
    companion object { const val RTC_WAKEUP = 0 }

    var due: Long? = null
    var exact: Boolean? = null
    var wake: PendingIntent? = null
    fun canScheduleExactAlarms() = false
    fun setExactAndAllowWhileIdle(type: Int, due: Long, wake: PendingIntent) = set(due, wake, true)
    fun setAndAllowWhileIdle(type: Int, due: Long, wake: PendingIntent) = set(due, wake, false)
    fun cancel(wake: PendingIntent) { due = null }
    private fun set(due: Long, wake: PendingIntent, exact: Boolean) {
        this.due = due
        this.wake = wake
        this.exact = exact
    }
}

class PendingIntent private constructor(val intent: Intent, val flags: Int) {
    companion object {
        const val FLAG_IMMUTABLE = 1
        const val FLAG_UPDATE_CURRENT = 2
        fun getActivity(context: Context, code: Int, intent: Intent, flags: Int) = PendingIntent(intent, flags)
        fun getBroadcast(context: Context, code: Int, intent: Intent, flags: Int) = PendingIntent(intent, flags)
    }
}
