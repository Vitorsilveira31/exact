package android.app

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle

open class Activity : Context() {
    val asked = mutableListOf<Pair<String, Int>>()
    fun requestPermissions(names: Array<String>, code: Int) { asked.add(names.single() to code) }
    fun runOnUiThread(task: Runnable) = task.run()
}

class NotificationChannel(val id: String, var name: CharSequence, var importance: Int) {
    var sound: Uri? = null
    fun setSound(sound: Uri?, use: Any?) { this.sound = sound }
}

class StatusBarNotification(val tag: String?, val notification: Notification)

/** Like the platform, `notify` drops a post without an error, and lists it only after `settle`. */
class NotificationManager {
    companion object { const val IMPORTANCE_NONE = 0 }

    var enabled = true
    val channels = mutableMapOf<String, NotificationChannel>()
    val shown = linkedMapOf<String?, Notification>()
    private val late = mutableListOf<() -> Unit>()
    var posts = 0
    var channelMs = 0L

    fun areNotificationsEnabled() = enabled
    fun createNotificationChannel(made: NotificationChannel) {
        Thread.sleep(channelMs)
        channels.getOrPut(made.id) { made }
    }
    fun getNotificationChannel(id: String) = channels.getValue(id)
    fun notify(tag: String, id: Int, post: Notification) {
        posts++
        if (enabled) late.add { shown[tag] = post }
    }
    fun cancel(tag: String, id: Int) { late.add { shown.remove(tag) } }
    fun settle() { late.forEach { it() }; late.clear() }
    val activeNotifications get() = shown.map { (tag, post) -> StatusBarNotification(tag, post) }.toTypedArray()
}

/** What the notification was built with, by the name of the setter. A setter newer than the phone fails. */
class Notification {
    companion object {
        val AUDIO_ATTRIBUTES_DEFAULT = Any()
        const val CATEGORY_PROGRESS = "progress"
        const val VISIBILITY_PRIVATE = 0
        const val VISIBILITY_PUBLIC = 1
    }

    val extras = Bundle()
    val parts = mutableMapOf<String, Any?>()
    val ongoing get() = parts["ongoing"] == true

    class ProgressStyle {
        class Segment(val length: Int)

        init { check(Build.VERSION.SDK_INT >= 36) { "ProgressStyle before Android 16" } }
        var whole = 0
        var progress = 0
        fun setProgressSegments(all: List<Segment>) = apply { whole = all.sumOf { it.length } }
        fun setProgress(at: Int) = apply { progress = at }
    }

    class Builder(context: Context, channel: String) {
        private val made = Notification().also { it.parts["channel"] = channel }
        private fun part(name: String, value: Any?) = apply { made.parts[name] = value }
        fun setSmallIcon(icon: Int) = part("icon", icon)
        fun setContentTitle(text: CharSequence?) = part("title", text)
        fun setContentText(text: CharSequence?) = part("text", text)
        fun setOngoing(on: Boolean) = part("ongoing", on)
        fun setOnlyAlertOnce(on: Boolean) = part("quiet", on)
        fun setTicker(text: CharSequence?) = part("ticker", text)
        fun setContentIntent(tap: PendingIntent) = part("tap", tap)
        fun setDeleteIntent(gone: PendingIntent) = part("delete", gone)
        fun addExtras(more: Bundle) = apply { made.extras.values.putAll(more.values) }
        fun setTimeoutAfter(ms: Long) = part("timeout", ms)
        fun setWhen(ms: Long) = part("when", ms)
        fun setShowWhen(on: Boolean) = this
        fun setCategory(name: String) = part("category", name)
        fun setStyle(style: ProgressStyle) = part("style", style)
        fun setShortCriticalText(text: String) = check(Build.VERSION.SDK_INT >= 36).let { part("chip", text) }
        fun setProgress(max: Int, at: Int, open: Boolean) = part("bar", max to at)
        fun setVisibility(kind: Int) = part("visibility", kind)
        fun setPublicVersion(other: Notification) = part("locked", other)
        fun build() = made
    }
}

class PendingIntent private constructor(val intent: Intent) {
    companion object {
        const val FLAG_IMMUTABLE = 1
        const val FLAG_UPDATE_CURRENT = 2
        fun getActivity(context: Context, code: Int, intent: Intent, flags: Int) = PendingIntent(intent)
        fun getBroadcast(context: Context, code: Int, intent: Intent, flags: Int) = PendingIntent(intent)
    }
}
