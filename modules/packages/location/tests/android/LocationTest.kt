package exact.android

import android.app.Activity
import android.content.pm.PackageManager
import android.location.Location
import android.os.Build
import android.os.Handler
import android.os.SystemClock
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import kotlin.coroutines.*

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/location"

private class Reading(
    permissions: (suspend (Set<String>) -> Map<String, Boolean>)? = null,
    val android: Activity = Activity(),
    session: ExactModuleContext? = null,
) {
    val context = ExactModuleContext(androidContext = android, session = session).also { it.permissions = permissions }
    var answer: ByteArray? = null
    var failure: Throwable? = null

    fun call(name: String) = apply {
        val invoke = suspend {
            GeneratedLocalCalls().invoke(context, ID, name, byteArrayOf(6, 0, 0, 0, 0)) { _, _, _, _ -> error("view") }
        }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) {
            answer = it.getOrNull()
            failure = it.exceptionOrNull()
        })
    }

    /** The status, then the position in name order. */
    fun result(): Pair<String, List<Double>?> {
        val value = Arguments(checkNotNull(answer) { "no answer: $failure" })
        return value.record(2) {
            val place = value.option { value.record(3) { List(3) { value.number() } } }
            value.text() to place
        }.also { value.end() }
    }

    fun finished(expected: String) {
        val (status, place) = result()
        check(status == expected && place == null) { "expected $expected, got $status $place" }
        check(android.location.updates.isEmpty() && android.watchers.isEmpty() && Handler.timers.isEmpty()) { "work left behind" }
    }
}

/** The app fetched its data and asks for a position after the person left. */
private fun askedWhileStopped(recent: Location?) {
    val android = granted().also { it.location.recent = recent }
    val calls = LocalCalls(android)
    // The activity has not started.
    Reading(android = android, session = calls.moduleContext).call("getCurrentPosition").finished("unavailable")
    calls.stopCalls(false)
    val back = Reading(android = android, session = calls.moduleContext).call("getCurrentPosition")
    check(back.answer != null == (recent != null)) { "the call after the return read nothing" }
    back.context.close()

    // The person leaves after the call read the providers and before it listens to them.
    val leaving = granted().also { it.location.onRead = { calls.stopCalls(true) } }
    Reading(android = leaving, session = calls.moduleContext).call("getCurrentPosition").finished("unavailable")

    // The person leaves while the call reads the recent position.
    calls.stopCalls(false)
    val late = granted().also {
        it.location.recent = recent
        it.location.onRecent = { calls.stopCalls(true) }
    }
    Reading(android = late, session = calls.moduleContext).call("getCurrentPosition").finished("unavailable")
}

/** The owner starts the session while the main thread is in `onCreate`. */
private fun askedAtLaunch() {
    val android = granted().also { it.location.recent = Location(37.5, -122.25, 80f, SystemClock.nanos) }
    val calls = LocalCalls(android)
    Handler.turn = { calls.stopCalls(false) }
    val launch = Reading(android = android, session = calls.moduleContext).call("getCurrentPosition")
    check(launch.result().first == "located") { "a call at launch got ${launch.result()}" }
}

private fun granted() = Activity().also { it.granted = true }

/** Waiting for a position, or a call that ended, must not refuse a button that opens another screen. */
private fun screenSlot() {
    val android = Activity()
    val calls = LocalCalls(android)
    calls.resumeCalls()
    val authorize = LocalCalls::class.java.declaredMethods.single { it.name == "authorize" }.apply { isAccessible = true }
    @Suppress("UNCHECKED_CAST")
    val leases = LocalCalls::class.java.getDeclaredField("leases").apply { isAccessible = true }
        .get(calls) as MutableMap<Long, ExactModuleContext>
    fun lease(id: Long) = ExactModuleContext(androidContext = android, postMainHook = { it() }).also { leases[id] = it }
    val names = setOf("android.permission.ACCESS_COARSE_LOCATION")
    var observed = 0L
    fun ask(id: Long, activation: Long = id) = lease(id).let {
        ExactPromptSlot(calls, id, activation, observed, it).allow(names)
        Reading(it.permissions, android)
    }
    fun present(id: Long) = runCatching { authorize.invoke(calls, id, id, observed, lease(id), emptySet<String>()) }
    fun answer() = calls.permissionResult(android.asked.last(), names.toTypedArray(), intArrayOf(PackageManager.PERMISSION_GRANTED))

    ask(1, activation = 0).call("getCurrentPosition").finished("prompt")
    check(android.asked.isEmpty())

    // The dialog pauses the activity, and Android answers before it resumes.
    val waiting = ask(2).call("getCurrentPosition")
    calls.pauseCalls()
    observed++
    check(answer() && waiting.answer == null && android.location.updates.isEmpty()) { "a reading before the return" }
    calls.resumeCalls()
    check(waiting.answer == null && android.location.updates.isNotEmpty())
    present(3).getOrThrow()
    leases.remove(3L)!!.retire()
    waiting.context.close()
    waiting.finished("unavailable")

    // The call ends while its dialog is open.
    val gone = ask(4).call("getCurrentPosition")
    check(present(5).isFailure) { "two dialogs shared the screen" }
    leases.remove(4L)!!.retire()
    check(gone.answer == null && gone.failure is IllegalStateException) { "a retired request answered ${gone.result()}" }
    check(!answer()) { "a late answer reached a retired request" }
    present(6).getOrThrow()
    leases.remove(6L)!!.retire()

    // The call ends before it can ask.
    val early = ask(7)
    val asked = android.asked.size
    leases.remove(7L)!!.retire()
    early.call("getCurrentPosition")
    check(early.answer == null && early.failure is IllegalStateException && android.asked.size == asked)
    present(8).getOrThrow()
    ask(9).call("getCurrentPosition").finished("prompt")
    leases.remove(8L)!!.retire()

    // Android ends its dialog without an answer.
    val interrupted = ask(10).call("getCurrentPosition")
    check(calls.permissionResult(android.asked.last(), emptyArray(), intArrayOf()))
    interrupted.finished("prompt")

    // A presenting operation can ask for coarse and fine location in one dialog.
    val location = listOf(names.single(), "android.permission.ACCESS_FINE_LOCATION")
    val request = lease(11)
    authorize.invoke(calls, 11L, 11L, observed, request, location.toSet())
    val count = android.asked.size
    var answer: Result<Map<String, Boolean>>? = null
    val askBoth = suspend {
        check(runCatching { request.requestPermissions(emptyList()) }.isFailure)
        check(runCatching { request.requestPermissions(location + location) }.isFailure)
        check(runCatching { request.requestPermissions(location + "other") }.isFailure)
        request.requestPermissions(location)
    }
    askBoth.startCoroutine(Continuation(EmptyCoroutineContext) { answer = it })
    check(android.asked.size == count + 1 && android.requested == location)
    val code = android.asked.last()
    calls.pauseCalls()
    observed++
    check(!calls.permissionResult(code, names.toTypedArray(), intArrayOf(0)))
    val reversed = location.reversed().toTypedArray()
    check(calls.permissionResult(code, reversed, intArrayOf(-1, PackageManager.PERMISSION_GRANTED)))
    check(!calls.permissionResult(code, reversed, intArrayOf(0, 0)) && answer == null)
    calls.resumeCalls()
    check(answer?.getOrThrow() == mapOf(location.first() to true, location.last() to false))
    leases.remove(11L)!!.retire()

    // The app leaves the foreground before the call can ask.
    calls.pauseCalls()
    ask(12).call("getCurrentPosition").finished("prompt")
}

fun main() {
    fun permission(context: Activity) = Arguments(Reading(android = context).call("geolocationPermission").answer!!)
        .run { record(1) { text() } }
    check(permission(Activity()) == "prompt" && permission(granted()) == "granted")

    // The host refuses a prompt that no press started.
    Reading({ throw SecurityException() }).call("getCurrentPosition").finished("prompt")
    val failed = Reading({ error("Android activity result codes exhausted") }).call("getCurrentPosition")
    check(failed.answer == null && failed.failure is IllegalStateException) { "a failed request answered ${failed.result()}" }
    Reading({ names -> names.associateWith { false } }).call("getCurrentPosition").finished("denied")

    val waiting = Reading({ names ->
        names.associateWith { it == "android.permission.ACCESS_COARSE_LOCATION" }
    }).call("getCurrentPosition")
    check(waiting.answer == null && waiting.android.location.updates.map { it.first } == listOf("network"))
    val listener = waiting.android.location.updates.single().second
    listener.onLocationChanged(Location(37.5, -122.25, 80f, SystemClock.nanos))
    val found = "located" to listOf(80.0, 37.5, -122.25)
    check(waiting.result() == found) { "got ${waiting.result()}" }
    check(waiting.android.location.updates.isEmpty() && Handler.timers.isEmpty())
    listener.onLocationChanged(Location(1.0, 1.0, 1f, SystemClock.nanos))
    check(waiting.result() == found) { "a second fix replied" }

    fun recent(ageSeconds: Long) = Reading(android = granted().also {
        it.location.recent = Location(37.5, -122.25, 80f, SystemClock.nanos - ageSeconds * 1_000_000_000)
    }).call("getCurrentPosition")
    check(recent(5).result() == found)
    val stale = recent(61)
    check(stale.answer == null) { "an old position was reused" }
    Handler.timers.single().second.run()
    stale.finished("timeout")

    val stopped = Reading(android = granted()).call("getCurrentPosition")
    stopped.context.close()
    stopped.finished("unavailable")
    Reading(android = granted().also { it.location.enabled = listOf("gps", "passive") })
        .call("getCurrentPosition").finished("unavailable")

    val hidden = Reading(android = granted()).call("getCurrentPosition")
    hidden.android.watchers.single().onActivityPaused(hidden.android)
    check(hidden.answer == null) { "a dialog over the app ended the request" }
    hidden.android.watchers.single().onActivityStopped(hidden.android)
    hidden.finished("unavailable")

    askedWhileStopped(null)
    askedWhileStopped(Location(37.5, -122.25, 80f, SystemClock.nanos))
    askedAtLaunch()
    screenSlot()

    Build.VERSION.SDK_INT = 31
    val satellites = Reading(android = granted()).call("getCurrentPosition").android.location.updates
    check(satellites.map { it.first } == listOf("gps", "network"))
}
