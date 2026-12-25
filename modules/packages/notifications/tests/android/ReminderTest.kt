package exact.android

import android.app.Activity
import android.app.Notification
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Intent
import android.os.Build
import exact.android.app.Answer
import exact.android.app.GeneratedLocalCalls
import kotlin.coroutines.*

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Unit>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/notifications"

private class Session(val android: Activity = Activity()) {
    val calls = GeneratedLocalCalls()
    val manager = android.notifications
    val asked = mutableListOf<String>()

    /** What the person answers, or null where no press allows the dialog. */
    var answer: Boolean? = null

    fun send(
        id: String, title: String = "Police", body: String? = null, tapUrl: String? = null, ask: Boolean? = null,
    ): Result<ByteArray> {
        val context = ExactModuleContext(androidContext = android)
        context.permission = { name ->
            asked.add(name)
            manager.enabled = checkNotNull(answer) { "Cannot present without a foreground activation" }
            manager.enabled
        }
        val arguments = Answer().apply {
            list(listOf(Unit), 1) {
                record(5) {
                    option(body, ::text)
                    text(id)
                    option(ask, ::boolean)
                    option(tapUrl, ::text)
                    text(title)
                }
            }
        }.finish()
        val invoke = suspend {
            calls.invoke(context, ID, "scheduleLocal", arguments) { _, _, _, _ -> error("view") }
        }
        var result: Result<ByteArray>? = null
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) { result = it })
        return checkNotNull(result) { "no answer" }
    }

    fun post(id: String): Notification = manager.shown.getValue("exact.reminder.$id")
}

private fun Notification.opens(path: String?) {
    val open = tap.intent
    check(open.data?.text == path?.let { "https://localhost$it" }) { "opens ${open.data}" }
    check(open.action == if (path == null) "main:dev.exact.ring" else Intent.ACTION_VIEW)
    check(open.flags == Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP) { "a tap opens a second page" }
    check(tap.flags and PendingIntent.FLAG_IMMUTABLE != 0 && leavesOnTap)
}

fun main() {
    val open = Session()
    open.send("a", body = "House 12", tapUrl = "/alarms/12?from=post", ask = true).getOrThrow()
    val first = open.post("a")
    first.opens("/alarms/12?from=post")
    check(first.title == "Police" && first.body == "House 12" && first.large == "House 12" && first.icon != 0)
    check(open.asked.isEmpty()) { "asked for a permission that the app has" }
    check(open.manager.channel?.name == "Ring")
    open.send("b", tapUrl = "/alarms/12?from=post").getOrThrow()
    check(open.post("b").tap.intent.identifier != first.tap.intent.identifier) { "two reminders share one tap" }
    open.send("b", title = "Fire").getOrThrow()
    check(open.manager.shown.size == 2 && open.post("b").title == "Fire") { "one id shows twice" }
    open.post("b").opens(null)
    check(open.send(" ").isFailure && open.send("c", tapUrl = "https://example.org").isFailure)

    fun off(answer: Boolean?) = Session().also {
        it.manager.enabled = false
        it.answer = answer
    }
    val allowed = off(true)
    allowed.send("a", ask = true).getOrThrow()
    check(allowed.asked == listOf("android.permission.POST_NOTIFICATIONS") && allowed.manager.shown.size == 1)
    for (answer in listOf(false, null)) {
        val refused = off(answer)
        check(refused.send("a", ask = true).isFailure) { "a dropped reminder was reported as sent" }
        check(refused.asked.size == 1)
    }
    val quiet = off(true)
    check(quiet.send("a").isFailure && quiet.asked.isEmpty()) { "asked without requestPermission" }
    val muted = Session()
    muted.send("a").getOrThrow()
    muted.manager.channel!!.importance = NotificationManager.IMPORTANCE_NONE
    check(muted.send("b").isFailure) { "a reminder on a blocked channel was reported as sent" }

    // Android 12 has no permission to ask for.
    Build.VERSION.SDK_INT = 32
    val earlier = off(true)
    check(earlier.send("a", ask = true).isFailure && earlier.asked.isEmpty())

    fun leave(finishing: Boolean) = Session().run {
        send("stays", tapUrl = "/").getOrThrow()
        send("goes").getOrThrow()
        send("directed").getOrThrow()
        send("directed", tapUrl = "/").getOrThrow()
        android.isFinishing = finishing
        (calls as AutoCloseable).close()
        check(send("late").isFailure) { "a reminder outlived its session" }
        manager.shown.keys.map { it.removePrefix("exact.reminder.") }
    }
    check(leave(true) == listOf("stays", "directed")) { leave(true) }
    check(leave(false) == listOf("stays", "goes", "directed")) { leave(false) }
}
