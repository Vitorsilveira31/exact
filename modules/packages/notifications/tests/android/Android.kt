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

/** Like the platform, `notify` drops a post without an error, and a channel that exists takes only a new name. */
class NotificationManager {
    companion object {
        const val IMPORTANCE_NONE = 0
        const val IMPORTANCE_DEFAULT = 3
    }

    var enabled = true
    val channels = mutableMapOf<String, NotificationChannel>()
    val shown = mutableMapOf<String, Notification>()
    fun areNotificationsEnabled() = enabled
    fun createNotificationChannel(made: NotificationChannel) { channels.getOrPut(made.id) { made }.name = made.name }
    fun createNotificationChannels(made: List<NotificationChannel>) = made.forEach(::createNotificationChannel)
    fun getNotificationChannel(id: String) = channels.getValue(id)
    fun notify(tag: String, id: Int, post: Notification) {
        if (enabled && getNotificationChannel(post.channel).importance != IMPORTANCE_NONE) shown[tag] = post
    }
    fun cancel(tag: String, id: Int) { shown.remove(tag) }
}

class Notification {
    companion object {
        val AUDIO_ATTRIBUTES_DEFAULT = Any()
    }

    lateinit var channel: String
    lateinit var tap: PendingIntent
    var icon = 0
    var title: CharSequence? = null
    var body: CharSequence? = null
    var large: CharSequence? = null
    var leavesOnTap = false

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
        fun build() = made
    }
}

class PendingIntent private constructor(val intent: Intent, val flags: Int) {
    companion object {
        const val FLAG_IMMUTABLE = 1
        const val FLAG_UPDATE_CURRENT = 2
        fun getActivity(context: Context, code: Int, intent: Intent, flags: Int) = PendingIntent(intent, flags)
    }
}
