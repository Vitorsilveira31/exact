package exact.modules.exact_notifications

import android.app.NotificationManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import android.util.Log
import com.google.android.gms.tasks.Task
import com.google.firebase.FirebaseApp
import com.google.firebase.messaging.FirebaseMessaging
import com.google.firebase.messaging.FirebaseMessagingService
import com.google.firebase.messaging.RemoteMessage
import exact.android.ExactCallFailure
import exact.android.ExactModuleContext
import exact.android.ExactPermissionDenied
import kotlin.coroutines.Continuation
import kotlin.coroutines.resume
import kotlin.coroutines.suspendCoroutine
import org.json.JSONObject

/** Where a server reaches this installation. */
internal class PushSubscription(val token: String, val apnsEnvironment: String?, val provider: String?)

/** A message that arrived. The web's worker sends its pages the same fields. */
internal class PushEvent(
    val kind: String, val title: String, val body: String, val tag: String, val action: String, val data: String, val navigate: String,
)

private const val ARRIVED = "exact.push.ARRIVED"

/** The messages that a slow page can leave unread. */
private const val UNREAD = 128

/** What an app can do about a word that Firebase puts in an error. */
private val advice = mapOf(
    "SERVICE_NOT_AVAILABLE" to "Try again later",
    "TIMEOUT" to "Try again later",
    "INTERNAL_SERVER_ERROR" to "Try again later",
    "MISSING_INSTANCEID_SERVICE" to "This phone needs Google Play services",
    "AUTHENTICATION_FAILED" to "Check google-services.json and its API key",
    "FIS_AUTH_ERROR" to "Check google-services.json and its API key",
    "INVALID_SENDER" to "Check google-services.json",
    "TOO_MANY_REGISTRATIONS" to "Too many apps on this phone use Firebase",
)

/** Registers the app with Firebase Cloud Messaging. Its address is a token, which every version of a server takes. */
@Suppress("DEPRECATION")
internal class PushProvider(private val reminders: ReminderProvider) {
    suspend fun subscribePush(context: ExactModuleContext): PushSubscription {
        val app = checkNotNull(context.androidContext).applicationContext
        val manager = app.getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT >= 33 && !manager.areNotificationsEnabled()) reminders.permit(context, true)
        if (!manager.areNotificationsEnabled()) throw ExactPermissionDenied("Allow notifications for this app in Settings")
        // The person can find the channels in Settings before the first message.
        manager.prepare(app, pushChannels)
        return PushSubscription(messaging(app).token.answer(), null, "fcm")
    }

    suspend fun unsubscribePush(context: ExactModuleContext) {
        messaging(checkNotNull(context.androidContext).applicationContext).deleteToken().answer()
    }

    /** Follows the messages that [PushService] gets, from now until the page stops reading. */
    suspend fun pushEvents(context: ExactModuleContext, emit: suspend (PushEvent) -> Unit): PushEvent {
        val app = checkNotNull(context.androidContext).applicationContext
        val unread = ArrayDeque<PushEvent>()
        var open = true
        var lost = false
        var reader: Continuation<Unit>? = null
        // Messages arrive on the main thread, and the page reads on another one.
        fun change(make: () -> Unit) = synchronized(unread) {
            make()
            reader.also { reader = null }
        }?.resume(Unit)
        val arrivals = object : BroadcastReceiver() {
            override fun onReceive(context: Context, intent: Intent) {
                val (title, body, tag, data, navigate) = checkNotNull(intent.getStringArrayExtra(ARRIVED))
                change { if (unread.size < UNREAD) unread.add(PushEvent("push", title, body, tag, "", data, navigate)) else lost = true }
            }
        }
        // Only this app holds the permission. It stands for the flag before Android 13.
        val own = "${app.packageName}.DYNAMIC_RECEIVER_NOT_EXPORTED_PERMISSION"
        val flags = if (Build.VERSION.SDK_INT >= 33) Context.RECEIVER_NOT_EXPORTED else 0
        app.registerReceiver(arrivals, IntentFilter(ARRIVED), own, null, flags)
        var registered = true
        fun unregister() {
            if (synchronized(unread) { registered.also { registered = false } }) app.unregisterReceiver(arrivals)
        }
        try {
            context.onStop {
                // Nothing resumes an emit that waits when the activity goes, so the call may never end.
                unregister()
                change { open = false }
            }
            while (true) {
                suspendCoroutine { call ->
                    val waits = synchronized(unread) { (open && !lost && unread.isEmpty()).also { if (it) reader = call } }
                    if (!waits) call.resume(Unit)
                }
                val next = synchronized(unread) {
                    check(open) { "Subscription retired" }
                    check(!lost) { "The page left $UNREAD messages unread" }
                    unread.removeFirst()
                }
                emit(next)
            }
        } finally {
            unregister()
        }
    }

    private fun messaging(app: Context): FirebaseMessaging {
        FirebaseApp.initializeApp(app)
        return FirebaseMessaging.getInstance()
    }

    private suspend fun <T> Task<T>.answer(): T = suspendCoroutine { call ->
        addOnCompleteListener { done ->
            call.resumeWith(runCatching { done.result }.recoverCatching { throw refused(done.exception ?: it) })
        }
    }

    /** Firebase messages can contain credentials of any length. Keep only known codes and exception types. */
    private fun refused(error: Throwable): ExactCallFailure {
        val causes = generateSequence(error) { it.cause }.take(8).toList()
        val known = advice.entries.find { (code, _) -> causes.any { code in it.message.orEmpty() } }
        val problem = "Firebase refused the call" + (known?.let { " with ${it.key}" } ?: "")
        val types = causes.joinToString(" > ") { it.javaClass.simpleName }
        Log.w("ExactPush", "$problem ($types)")
        val step = known?.value ?: "Check the exception type in the ExactPush log"
        return ExactCallFailure("Unavailable", "$problem. $step")
    }
}

/**
 * Posts a message that arrives while the app is open, and one that carries only data, and tells the open page.
 * Its base class posts the others. Android can start it without the app's activity.
 */
class PushService : FirebaseMessagingService() {
    override fun onCreate() {
        // The app starts Firebase at its first use, not with every process.
        FirebaseApp.initializeApp(this)
        super.onCreate()
        // Both kinds of post need a channel that exists, also one that an update of the app added.
        getSystemService(NotificationManager::class.java).prepare(this, pushChannels)
    }

    override fun onMessageReceived(message: RemoteMessage) {
        val data = message.data
        val fields =
            message.notification?.run { listOf(title, body, channelId, tag) }
                ?: listOf("title", "body", "channelId", "tag").map(data::get)
        val (title, body, named, chosen) = fields.map { it?.ifEmpty { null } }
        val path = data["navigate"]?.takeIf { it.startsWith("/") }
        if (PUSH_EVENTS) announce(title, body, chosen, data, path)
        if (title == null && body == null) return
        if (QUIET_PUSH && path != null && quietPush(path)) return
        val channel = pushChannels.find { it.id == named }?.id ?: CHANNEL
        // Firebase uses the tag of a message in the same way, so both kinds of post replace each other.
        val tag = chosen ?: "exact.push.${message.messageId}"
        getSystemService(NotificationManager::class.java)
            .notify(tag, 0, note(this, channel, tag, title ?: label(this), body, path).build())
    }
    private fun announce(title: String?, body: String?, tag: String?, data: Map<String, String>, path: String?) {
        val fields = arrayOf(title.orEmpty(), body.orEmpty(), tag.orEmpty(), JSONObject(data).toString(), path.orEmpty())
        sendBroadcast(Intent(ARRIVED).setPackage(packageName).putExtra(ARRIVED, fields))
    }
}
