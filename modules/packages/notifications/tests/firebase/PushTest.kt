package exact.android

import android.app.Activity
import android.content.Context
import android.os.Build
import android.util.Log
import com.google.firebase.FirebaseApp
import com.google.firebase.messaging.FirebaseMessaging
import com.google.firebase.messaging.RemoteMessage
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import exact.modules.exact_notifications.PushService
import java.io.File
import java.io.IOException
import java.util.concurrent.ExecutionException
import java.util.zip.ZipFile
import kotlin.coroutines.*

object QuietPush {
    fun shown(path: String) = path == "/alarms/9"
}

/** One run of the app. [answer] is what the person says to the permission request. */
private class Watch(private val answer: Boolean? = null) {
    val android = Activity().also { it.notifications.enabled = answer == null }
    val asked = mutableListOf<String>()
    private val calls = GeneratedLocalCalls()

    fun call(name: String, arguments: ByteArray = Answer().apply { list(emptyList<Unit>(), 1) {} }.finish()): Result<ByteArray> {
        val context = ExactModuleContext(androidContext = android)
        context.permissions = { names ->
            val name = names.single()
            asked.add(name)
            val allowed = checkNotNull(answer)
            android.notifications.enabled = allowed
            mapOf(name to allowed)
        }
        var result: Result<ByteArray>? = null
        val invoke = suspend { calls.invoke(context, "local/@exact/notifications", name, arguments) { _, _, _, _ -> error("view") } }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) { result = it })
        return checkNotNull(result) { "$name waits" }
    }

    /** The fields arrive in name order. */
    fun subscribe() = call("subscribePush").map { bytes ->
        Arguments(bytes).run { record(3) { Triple(option { text() }, option { text() }, text()) } }
    }
}

private fun Result<*>.denied() = exceptionOrNull() is ExactPermissionDenied

/** Android makes the service for each message, also in a process that never had an activity. */
private fun deliver(message: RemoteMessage, service: PushService = PushService().also { it.onCreate() }) =
    service.apply { onMessageReceived(message) }.notifications

/** A page that reads the messages. [reads] is what it does with each one before it takes the next. */
private class Page(android: Activity, reads: suspend (List<String>) -> Unit = {}) {
    val events = mutableListOf<List<String>>()
    var ended: Throwable? = null
    val context = ExactModuleContext(androidContext = android, publish = { bytes ->
        // The fields arrive in name order: action, body, data, kind, navigate, tag, title.
        val event = Arguments(bytes).run { record(7) { List(7) { text() } } }
        events.add(event)
        reads(event)
    })

    init {
        val none = Answer().apply { list(emptyList<Unit>(), 1) {} }.finish()
        val read = suspend { GeneratedLocalCalls().invoke(context, "local/@exact/notifications", "pushEvents", none) { _, _, _, _ -> error("view") } }
        read.startCoroutine(Continuation(EmptyCoroutineContext) { ended = it.exceptionOrNull() })
    }
}

/** An open page gets each message once, whether or not it shows, and nothing after it stops reading. */
private fun messagesReachTheOpenPage() {
    val android = Activity()
    fun arrive(message: RemoteMessage) = deliver(message, PushService().also { it.broadcasts = android.broadcasts; it.onCreate() })
    arrive(RemoteMessage("before", mapOf("title" to "Early")))
    val page = Page(android)
    val receiver = android.broadcasts.registered.single()
    check(receiver.flags == Context.RECEIVER_NOT_EXPORTED && receiver.permission == "dev.exact.ring.DYNAMIC_RECEIVER_NOT_EXPORTED_PERMISSION") {
        "another app can send a message"
    }
    val shown = arrive(RemoteMessage("e1", mapOf("navigate" to "/alarms/12", "say" to "\"now\""), RemoteMessage.Notification("Fire", "House 12", "police", "duty")))
    val data = """{"navigate":"/alarms/12","say":"\"now\""}"""
    check(page.events.single() == listOf("", "House 12", data, "push", "/alarms/12", "duty", "Fire")) { page.events }
    shown.shown.values.single().opens("/alarms/12")
    check(arrive(RemoteMessage("e2", mapOf("refresh" to "1", "navigate" to "https://example.org"))).shown.isEmpty())
    check(page.events.size == 2 && page.events[1][4] == "" && page.events[1][6] == "") { "a silent message did not reach the page" }
    val fields = mapOf("title" to "Fire", "body" to "House 9")
    for (message in listOf(
        RemoteMessage("quiet", mapOf("navigate" to "/alarms/9"), RemoteMessage.Notification("Fire", "House 9")),
        RemoteMessage("quiet-data", fields + ("navigate" to "/alarms/9")),
    )) {
        check(arrive(message).shown.size == if (File("alarm/quiet-push").exists()) 0 else 1) { "${message.messageId} on its page" }
        check(page.events.last()[4] == "/alarms/9")
    }
    for (other in listOf(fields, fields + ("navigate" to "/alarms/12"))) {
        check(arrive(RemoteMessage("other", other)).shown.size == 1) { "a message for another page is quiet" }
    }
    val second = Page(android)
    page.context.close()
    check(arrive(RemoteMessage("e3", mapOf("title" to "Late"))).shown.size == 1)
    check(page.events.size == 6 && page.ended != null) { "a message reached a page that stopped reading" }
    check(second.events.single()[6] == "Late")
    second.context.close()
    check(android.broadcasts.registered.isEmpty()) { "a receiver outlives its page" }

    // The activity can go while the page still reads. Then nothing resumes the call.
    val gone = Page(android) { suspendCoroutine<Unit> {} }
    arrive(RemoteMessage("g", mapOf("title" to "Gone")))
    gone.context.close()
    check(gone.ended == null && android.broadcasts.registered.isEmpty()) { "a receiver outlives its activity" }

    var held: Continuation<Unit>? = null
    val slow = Page(android) { suspendCoroutine { held = it } }
    repeat(3) { arrive(RemoteMessage("s$it", mapOf("title" to "$it"))) }
    repeat(3) { checkNotNull(held).resume(Unit) }
    check(slow.events.map { it[6] } == listOf("0", "1", "2")) { "the page read ${slow.events}" }
    repeat(130) { arrive(RemoteMessage("t$it", mapOf("title" to "$it"))) }
    checkNotNull(held).resume(Unit)
    check("unread" in slow.ended?.message.orEmpty() && android.broadcasts.registered.isEmpty()) { "messages were lost without an error" }
    Build.VERSION.SDK_INT = 32
    val earlier = Page(android)
    check(android.broadcasts.registered.single().flags == 0) { "Android 12 does not know the flag" }
    earlier.context.close()
    Build.VERSION.SDK_INT = 33
}

fun main() {
    messagesReachTheOpenPage()
    FirebaseApp.starts = 0
    val open = Watch()
    check(FirebaseApp.starts == 0 && FirebaseMessaging.asked == 0) { "Firebase starts before the app asks for it" }
    check(open.subscribe().getOrThrow() == Triple(null, "fcm", "first") && open.asked.isEmpty())
    check(open.android.notifications.channels.run { getValue("police").importance == 4 && getValue("default").name == "Ring" }) {
        "Firebase finds no channel for a message in the background"
    }
    FirebaseMessaging.current = "second"
    check(open.subscribe().getOrThrow().third == "second") { "a replaced token was not read" }
    FirebaseMessaging.deletionFailure = IOException("TIMEOUT")
    val failed = open.call("unsubscribePush").exceptionOrNull() as? ExactCallFailure
    check(failed?.code == "Unavailable" && failed.reason == "Firebase refused the call with TIMEOUT. Try again later")
    check(FirebaseMessaging.current == "second" && "TIMEOUT" in Log.warnings.single())
    FirebaseMessaging.deletionFailure = null
    open.call("unsubscribePush").getOrThrow()
    check(FirebaseMessaging.current == null)
    // Firebase wraps its errors. The last one has no message.
    val installation = "dGhpcyBpcyBub3Q"
    val token = "$installation:" + "APA91b-_".repeat(18)
    for ((error, reason) in listOf(
        IOException(ExecutionException(IOException("SERVICE_NOT_AVAILABLE"))) to "Firebase refused the call with SERVICE_NOT_AVAILABLE. Try again later",
        IOException("FIS_AUTH_ERROR for $token key=short-secret") to "Firebase refused the call with FIS_AUTH_ERROR. Check google-services.json and its API key",
        IOException("The project is off") to "Firebase refused the call. Check the exception type in the ExactPush log",
        Exception() to "Firebase refused the call. Check the exception type in the ExactPush log",
    )) {
        FirebaseMessaging.refusal = error
        Log.warnings.clear()
        val failure = open.subscribe().exceptionOrNull() as? ExactCallFailure
        check(failure?.code == "Unavailable" && failure.reason == reason) { "$error gives $failure" }
        val line = Log.warnings.single()
        check(reason.substringBefore(".") in line && error.javaClass.simpleName in line) { "missing cause in $line" }
        check(installation !in line && "APA91b" !in line && "short-secret" !in line) { "the log has $line" }
    }
    FirebaseMessaging.current = "third"

    val allowed = Watch(true)
    check(allowed.subscribe().isSuccess && allowed.asked == listOf("android.permission.POST_NOTIFICATIONS"))
    val before = FirebaseMessaging.asked
    val refused = Watch(false)
    check(refused.subscribe().denied() && refused.asked.size == 1 && FirebaseMessaging.asked == before) { "subscribed without permission" }
    Build.VERSION.SDK_INT = 32
    val earlier = Watch(true)
    check(earlier.subscribe().denied() && earlier.asked.isEmpty()) { "asked for a permission that Android 12 does not have" }
    Build.VERSION.SDK_INT = 33

    val front = deliver(
        RemoteMessage("m1", mapOf("navigate" to "/alarms/12"), RemoteMessage.Notification("Fire", "House 12", "police")),
    )
    front.shown.values.single().run {
        check(title == "Fire" && body == "House 12" && large == "House 12" && channel == "police" && leavesOnTap)
        opens("/alarms/12")
    }
    check(front.channels.getValue("police").importance == 4)

    FirebaseApp.starts = 0
    val service = PushService().also { it.onCreate() }
    val first = RemoteMessage("m2", mapOf("title" to "Police", "body" to "House 9", "channelId" to "police", "navigate" to "/alarms/8"))
    deliver(first, service).shown.values.single().run {
        check(title == "Police" && body == "House 9" && channel == "police")
        opens("/alarms/8")
    }
    check(deliver(first, service).shown.size == 1) { "a repeated message shows twice" }
    check(deliver(RemoteMessage("m3", first.data), service).shown.size == 2) { "a second message replaced the first" }

    // Two messages with one tag replace each other, as they do when Firebase posts them.
    val tagged = PushService().also { it.onCreate() }
    for (id in listOf("m4", "m5")) deliver(RemoteMessage(id, notification = RemoteMessage.Notification(id, null, tag = "duty")), tagged)
    deliver(RemoteMessage("m5b", mapOf("title" to "m5b", "tag" to "duty")), tagged)
    check(tagged.notifications.shown.run { keys.single() == "duty" && values.single().title == "m5b" }) { "a tag was ignored" }

    deliver(RemoteMessage("m6", mapOf("body" to "Shift", "channelId" to "gone", "navigate" to "https://example.org"))).shown.values.single().run {
        check(channel == "default" && title == "Ring") { "$title on $channel" }
        opens(null)
    }
    for (data in listOf(mapOf("refresh" to "1"), mapOf("title" to "", "body" to ""))) {
        check(deliver(RemoteMessage("m7", data)).shown.isEmpty()) { "a message without text was shown" }
    }

    // A tap on a message that Firebase showed starts the app with the message's data.
    check(exactPushPath { mapOf("navigate" to "/alarms/7")[it] } == "/alarms/7" && exactPushPath { "https://example.org" } == null)

    val packed = ZipFile("alarm/sounds.zip").use { zip -> zip.entries().toList().map { it.name } }
    check(packed == listOf("values_strings.arsc.flat")) { "packed $packed" }
    check(listOf("resources.jar", "ExactKeep.json", "ExactModules.json").all { File("alarm/$it").isFile }) {
        "the build drops what the libraries ask for"
    }
}
