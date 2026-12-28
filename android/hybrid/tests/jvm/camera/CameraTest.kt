package exact.local.camera

import android.content.Context
import exact.android.ExactModuleContext

private class FakeLens(val front: Boolean) : Lens {
    lateinit var answer: (Boolean) -> Unit
    lateinit var closed: () -> Unit
    override fun start(result: (Boolean) -> Unit) { answer = result }
    override fun close(completion: () -> Unit) { closed = completion }
}

suspend fun main() {
    // There is no permission request slot outside a foreground press.
    check(requestCamera(ExactModuleContext(Context())))
    val lenses = mutableListOf<FakeLens>()
    val phases = mutableListOf<String>()
    val feed = Preview({ FakeLens(it).also(lenses::add) }, phases::add, { phases.add("failed") })
    feed.select(false)
    feed.show(true)
    val first = lenses.single()
    feed.select(true)
    first.answer(true)
    check(phases == listOf("starting"))
    first.closed()
    val second = lenses[1]
    check(second.front)
    second.answer(false)
    feed.retake { error("no photo") }
    second.closed()
    check(lenses.size == 2 && phases.last() == "failed")

    feed.select(false)
    val back = lenses[2]
    back.answer(true)
    feed.retake { error("live") }
    feed.select(true)
    back.closed()
    val front = lenses[3]
    front.answer(true)
    check(front.front && phases.last() == "live")
    feed.shutter {
        feed.select(false)
        true
    }
    feed.shutter { error("already held") }
    feed.show(false)
    feed.select(true)
    feed.show(true)
    check(phases.last() == "review" && lenses.size == 4)
    var cleared = false
    feed.retake { cleared = true }
    check(cleared && lenses.size == 4)
    front.closed()
    val last = lenses[4]
    check(last.front && phases.last() == "starting")
    feed.destroy()
    last.answer(true)
    last.closed()
    check(phases.last() == "starting" && lenses.size == 5)

    for (lostBeforeClose in listOf(true, false)) {
        val device = DeviceClose()
        device.opening()
        if (lostBeforeClose) device.ended()
        var releases = 0
        device.await { releases++ }
        if (!lostBeforeClose) {
            check(releases == 0)
            device.ended()
        }
        check(releases == 1)
        device.ended()
        check(releases == 1)
    }
    println("CameraTest passed")
}
