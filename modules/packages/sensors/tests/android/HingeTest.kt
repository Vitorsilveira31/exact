package exact.android

import android.app.Activity
import android.hardware.SensorEvent
import android.os.Build
import android.os.Handler
import android.view.Choreographer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import kotlin.coroutines.*

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private fun reading(bytes: ByteArray) = Arguments(bytes).run {
    record(2) {
        val angle = option { number() }
        angle to text()
    }.also { end() }
}

/** One page that reads the hinge. Its samples wait for the frame that the test draws. */
private class Page(val android: Activity = Activity(), stopped: Boolean = false, cancel: Boolean = false) {
    private val frames = mutableListOf<Choreographer.FrameCallback>()
    private val samples = mutableListOf<Pair<Double?, String>>()
    var answer: Result<ByteArray>? = null
    val context = ExactModuleContext(
        androidContext = android,
        scheduleFrameHook = { frames.add(it) },
        cancelFrameHook = { frames.remove(it) },
        publish = { samples.add(reading(it)) },
    ).also { it.stopped = stopped }

    init {
        val invoke = suspend {
            GeneratedLocalCalls().invoke(context, "local/@exact/sensors", "hingeChanges", byteArrayOf(6, 0, 0, 0, 0)) { _, _, _, _ -> error("view") }
        }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) { answer = it })
        if (cancel) context.retire()
        Handler.drain()
    }

    fun turn(degrees: Float) = android.sensors.listeners.single().onSensorChanged(SensorEvent(floatArrayOf(degrees)))

    fun shows(angle: Double?, status: String) {
        check(frames.isNotEmpty()) { "nothing changed, expected $angle $status" }
        frames.removeAt(0).doFrame(1)
        val last = samples.single().also { samples.clear() }
        check(last == angle to status) { "expected $angle $status, got $last" }
    }

    fun unchanged() = check(frames.isEmpty()) {
        frames.removeAt(0).doFrame(1)
        "a change to ${samples.last()}"
    }

    fun leave() {
        context.close()
        check(android.sensors.listeners.isEmpty() && android.watchers.isEmpty()) { "work left behind" }
    }
}

private fun theAngleNamesTheStatus() {
    val page = Page()
    page.unchanged()
    for ((degrees, status) in listOf(0f to "closed", 1f to "partiallyOpen", 100f to "partiallyOpen", 179f to "partiallyOpen", 180f to "fullyOpen", 360f to "fullyOpen")) {
        page.turn(degrees)
        page.shows(degrees.toDouble(), status)
    }
    page.turn(360f)
    page.unchanged()
    page.leave()
}

/** Behind another app the sensor rests, and the page keeps its angle until the next reading. */
private fun aStoppedActivityRestsTheSensor() {
    val page = Page()
    page.turn(100f)
    page.shows(100.0, "partiallyOpen")
    val sensor = page.android.sensors
    val listener = sensor.listeners.single()
    val watcher = page.android.watchers.single()
    val other = Activity()
    watcher.onActivityStopped(other)
    check(sensor.listeners.singleOrNull() === listener) { "another activity stopped the sensor" }
    watcher.onActivityStopped(page.android)
    check(sensor.listeners.isEmpty()) { "the sensor ran behind another app" }
    watcher.onActivityStarted(other)
    check(sensor.listeners.isEmpty()) { "another activity started the sensor" }
    listener.onSensorChanged(SensorEvent(floatArrayOf(110f)))
    page.unchanged()
    watcher.onActivityStarted(page.android)
    watcher.onActivityStarted(page.android)
    page.unchanged()
    page.turn(130f)
    page.shows(130.0, "partiallyOpen")
    page.leave()

    val hidden = Page(stopped = true)
    check(hidden.android.sensors.listeners.isEmpty()) { "a call behind another app started the sensor" }
    hidden.unchanged()
    hidden.android.watchers.single().onActivityStarted(hidden.android)
    hidden.turn(90f)
    hidden.shows(90.0, "partiallyOpen")
    hidden.leave()
}

private fun withoutAHinge() {
    fun ended(page: Page) {
        check(reading(page.answer!!.getOrThrow()) == null to "none")
        page.leave()
    }
    ended(Page(Activity().also { it.sensors.hinge = null }))
    Build.VERSION.SDK_INT = 29
    ended(Page())
    Build.VERSION.SDK_INT = 36
    val refused = Page(Activity().also { it.sensors.starts = false })
    refused.shows(null, "none")
    refused.leave()
}

private fun leaveBeforeMainRuns() {
    val page = Page(cancel = true)
    page.answer!!.getOrThrow()
    page.unchanged()
    check(page.android.sensors.listeners.isEmpty() && page.android.watchers.isEmpty())
}

fun main() {
    theAngleNamesTheStatus()
    aStoppedActivityRestsTheSensor()
    withoutAHinge()
    leaveBeforeMainRuns()
}
