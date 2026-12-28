package exact.android

import android.app.Activity
import android.app.AlarmManager
import android.app.PendingIntent
import android.content.Intent
import android.os.Build
import exact.android.app.Answer
import exact.android.app.GeneratedLocalCalls
import exact.modules.exact_notifications.ReminderAlarms
import exact.modules.exact_notifications.ReminderProvider
import exact.modules.exact_notifications.ReminderReceiver
import java.time.LocalDateTime
import java.time.ZoneId
import java.util.TimeZone
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

private fun local(text: String) = LocalDateTime.parse(text).atZone(ZoneId.systemDefault()).toInstant().toEpochMilli()

/** A phone with one app. Each alarm finds a new process, which knows only what the app stored. */
private class Phone(start: String) {
    val android = Activity().also { it.resources.drawables["exact_notification_icon"] = 77 }
    var now = local(start)
    private val alarms get() = android.alarms
    private val manager get() = android.notifications
    private fun provider() = ReminderProvider(emptyList(), ReminderAlarms { now })
    private var open = provider()

    private fun call(block: suspend () -> Unit): Result<Unit> {
        var result: Result<Unit>? = null
        block.startCoroutine(Continuation(EmptyCoroutineContext) { result = it })
        return checkNotNull(result)
    }

    fun send(id: String, title: String = id, at: Double? = null, daily: String? = null, path: String? = null, group: String? = null) = call {
        val summary = if (id == group) true else null
        open.scheduleLocal(ExactModuleContext(androidContext = android), id, title, null, path, null, group, summary, null, at, daily)
    }

    fun remove(id: String) = call { open.cancelLocal(ExactModuleContext(androidContext = android), id) }.getOrThrow()

    /** Opens a second window and gives the first. */
    fun window() = open.also { open = provider() }

    fun leave(window: ReminderProvider = open) {
        android.isFinishing = true
        window.close()
        android.isFinishing = false
        if (window === open) open = provider()
    }

    /** What starts the receiver: an alarm, a restart, or a change of the clock. */
    fun wake() = ReminderAlarms { now }.wake(android)

    /** Lets time pass and gives what was posted, with the time of each post. */
    fun until(text: String): List<String> {
        val end = local(text)
        val posted = mutableListOf<String>()
        while (true) {
            val due = alarms.due?.takeIf { it <= end } ?: break
            check(due > now) { "an alarm repeats at once" }
            // A moment before the alarm, nothing shows, even if something else starts the receiver.
            now = due - 1
            wake()
            check(shown().isEmpty()) { "early: ${shown()}" }
            now = due
            alarms.due = null
            wake()
            posted += shown().map { "$it ${LocalDateTime.ofInstant(java.time.Instant.ofEpochMilli(now), ZoneId.systemDefault())}" }
            manager.shown.clear()
        }
        now = end
        return posted
    }

    fun shown() = manager.shown.values.map { it.title.toString() }.sorted()
    fun clear() = manager.shown.clear()
    val waits get() = alarms.due != null
}

private fun same(actual: Any?, expected: Any?) = check(actual == expected) { "$actual, not $expected" }

fun main() {
    TimeZone.setDefault(TimeZone.getTimeZone("America/New_York"))

    // One absolute time and two days, over the night when daylight saving time starts.
    val phone = Phone("2026-03-07T07:00")
    phone.send("rent", at = local("2026-03-07T12:00").toDouble() - 0.5, path = "/rent").getOrThrow()
    phone.send("walk", daily = "08:30").getOrThrow()
    phone.leave()
    same(phone.shown(), emptyList<String>())
    check(phone.android.alarms.exact == false) { "an exact alarm without the permission" }
    same(phone.until("2026-03-08T20:00"), listOf("walk 2026-03-07T08:30", "rent 2026-03-07T12:00", "walk 2026-03-08T08:30"))

    // Another run of the app cancels. Neither an alarm on its way nor a restart brings the reminder back.
    phone.remove("walk")
    check(!phone.waits)
    phone.now = local("2026-03-09T09:00")
    phone.wake()
    same(phone.shown(), emptyList<String>())
    check(!phone.waits) { "a cancelled reminder waits again" }

    // A reminder shows in place of the one with its id.
    phone.send("walk", daily = "10:00").getOrThrow()
    phone.send("walk", "run", at = local("2026-03-09T11:00").toDouble()).getOrThrow()
    same(phone.until("2026-03-11T00:00"), listOf("run 2026-03-09T11:00"))
    phone.send("walk", daily = "10:00").getOrThrow()
    phone.send("walk", "now").getOrThrow()
    same(phone.shown(), listOf("now"))
    check(!phone.waits) { "a replaced reminder waits" }
    phone.send("walk", daily = "10:00").getOrThrow()
    same(phone.shown(), emptyList<String>())
    phone.remove("walk")

    // A time that has passed.
    phone.send("late", at = -1.0).getOrThrow()
    same(phone.shown(), listOf("late"))
    check(phone.android.notifications.shown.values.single().icon == 77) { "the app's own icon is not shown" }
    check(!phone.waits)
    phone.leave()
    same(phone.shown(), listOf("late"))
    phone.clear()

    // The phone was off at the time.
    phone.send("walk", daily = "10:00").getOrThrow()
    phone.send("rent", at = local("2026-03-11T12:00").toDouble()).getOrThrow()
    phone.android.alarms.due = null
    phone.now = local("2026-03-12T09:00")
    phone.wake()
    same(phone.shown(), listOf("rent", "walk"))
    phone.clear()
    same(phone.until("2026-03-12T11:00"), listOf("walk 2026-03-12T10:00"))

    // 10:00 comes later in the west.
    TimeZone.setDefault(TimeZone.getTimeZone("America/Los_Angeles"))
    phone.now = local("2026-03-13T06:00")
    phone.wake()
    same(phone.until("2026-03-13T12:00"), listOf("walk 2026-03-13T10:00"))

    // A timed reminder replaces one of another window, which then closes. Its group stays with it.
    phone.send("tea", group = "trip").getOrThrow()
    phone.send("trip", group = "trip").getOrThrow()
    val first = phone.window()
    phone.send("tea", "timed", at = local("2026-03-13T13:00").toDouble(), group = "trip").getOrThrow()
    phone.now = local("2026-03-13T13:00")
    phone.wake()
    phone.leave(first)
    same(phone.shown(), listOf("timed", "trip"))
    phone.remove("tea")
    same(phone.shown(), listOf("trip"))
    phone.clear()

    for (daily in listOf("8:30", "24:00", "08:60", "08:30:00", "")) check(phone.send("a", daily = daily).isFailure) { daily }
    check(phone.send("a", at = 8.64e15 + 2).isFailure && phone.send("a", at = Double.NaN).isFailure)
    check(phone.send("a", at = 1.0, daily = "08:30").isFailure)

    Build.VERSION.SDK_INT = 30
    phone.wake()
    check(phone.android.alarms.exact == true) { "a late alarm where the app can have an exact one" }

    // The generated call and the receiver of the manifest read the clock of the device.
    val android = Activity().also { it.resources.drawables["exact_notification_icon"] = 77 }
    val context = ExactModuleContext(androidContext = android)
    val arguments = Answer().apply {
        list(listOf(Unit), 1) {
            record(10) {
                option(System.currentTimeMillis() + 3.6e6, ::number)
                repeat(5) { option(null, ::text) }
                text("rent")
                repeat(2) { option(null, ::text) }
                text("Rent")
            }
        }
    }.finish()
    val send = suspend {
        GeneratedLocalCalls().invoke(context, "local/@exact/notifications", "scheduleLocal", arguments) { _, _, _, _ -> error("view") }
    }
    send.startCoroutine(Continuation(EmptyCoroutineContext) { it.getOrThrow() })
    val wake = checkNotNull(android.alarms.wake)
    check(wake.intent.component == ReminderReceiver::class.java && wake.flags and PendingIntent.FLAG_IMMUTABLE != 0)
    ReminderReceiver().onReceive(android, Intent("alarm"))
    check(android.notifications.shown.isEmpty() && android.alarms.due != null)
}
