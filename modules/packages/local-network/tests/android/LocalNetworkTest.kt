package exact.android

import android.app.Activity
import android.net.Network
import android.net.NetworkCapabilities
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import android.os.Handler
import android.view.Choreographer
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import java.net.InetAddress
import kotlin.coroutines.*

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val TYPE = "_speaker._tcp"

private data class Service(val name: String, val host: String, val port: Long, val txt: Map<String, String> = emptyMap())

private fun answered(bytes: ByteArray) = Arguments(bytes).run {
    record(2) {
        val services = list(100) {
            record(4) {
                val host = text()
                val name = text()
                val port = integer()
                val txt = list(100) { record(2) { text() to text() } }
                check(txt == txt.sortedBy { it.first }) { "the keys are out of order: $txt" }
                Service(name, host, port, txt.toMap())
            }
        }
        text() to services
    }.also { end() }
}

/** One page that reads the stream. Its samples wait for the frame that the test draws. */
private class Page(val android: Activity, private val calls: GeneratedLocalCalls = GeneratedLocalCalls()) {
    private val frames = mutableListOf<Choreographer.FrameCallback>()
    private val samples = mutableListOf<Pair<String, List<Service>>>()
    val context = ExactModuleContext(
        androidContext = android,
        scheduleFrameHook = { frames.add(it) },
        cancelFrameHook = { frames.remove(it) },
        publish = { samples.add(answered(it)) },
    )
    val search get() = android.nsd.searches.single().also { check(it.first == TYPE) }.second

    init {
        val type = Answer().run {
            list(listOf(TYPE), 1) { record(1) { text(it) } }
            finish()
        }
        val invoke = suspend {
            calls.invoke(context, "local/@exact/local-network", "nearbyServices", type) { _, _, _, _ -> error("view") }
        }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) { })
    }

    fun shows(status: String, vararg services: Service) {
        val expected = status to services.toList()
        check(frames.isNotEmpty()) { "nothing changed, expected $expected" }
        frames.removeAt(0).doFrame(1)
        val last = samples.single().also { samples.clear() }
        check(last == expected) { "expected $expected, got $last" }
    }

    fun unchanged() = check(frames.isEmpty()) {
        frames.removeAt(0).doFrame(1)
        "a change to ${samples.last()}"
    }

    fun leave() {
        context.close()
        android.run {
            check(nsd.searches.isEmpty() && nsd.followed.isEmpty() && watchers.isEmpty() && wifi.held == 0) { "work left behind" }
            check(connectivity.callbacks.isEmpty() && Handler.timers.isEmpty()) { "work left behind" }
        }
    }
}

private fun home(vararg transports: Int = intArrayOf(NetworkCapabilities.TRANSPORT_WIFI)) = Activity().also {
    for (transport in transports) it.connectivity.networks[Network()] = NetworkCapabilities(transport)
}

private fun info(name: String, port: Int = 80, vararg addresses: String, txt: Map<String, ByteArray?> = emptyMap()) =
    NsdServiceInfo(name).also {
        it.port = port
        it.attributes = txt
        it.hostAddresses = addresses.map(InetAddress::getByName)
        it.host = it.hostAddresses.firstOrNull()
    }

private fun onAndroid14AndLater() {
    val page = Page(home())
    val nsd = page.android.nsd
    page.shows("searching")
    check(page.android.wifi.held == 0) { "Android 14 holds the lock itself" }

    page.search.onServiceFound(info("Kitchen"))
    page.search.onServiceFound(info("Bath"))
    page.unchanged()
    val txt = mapOf("room" to "küche".encodeToByteArray(), "id" to byteArrayOf(-1, 0), "beta" to null)
    nsd.followed["Kitchen"]!!.onServiceUpdated(info("Kitchen", 8080, "fe80::1", "fd00::2", "192.0.2.20", txt = txt))
    val kitchen = Service("Kitchen", "192.0.2.20", 8080, mapOf("beta" to "", "room" to "küche"))
    page.shows("searching", kitchen)
    nsd.followed["Bath"]!!.onServiceUpdated(info("Bath", 80, "fe80::3"))
    page.unchanged()
    nsd.followed["Bath"]!!.onServiceUpdated(info("Bath", 80, "fe80::3", "fd00::3"))
    page.shows("searching", Service("Bath", "[fd00:0:0:0:0:0:0:3]", 80), kitchen)

    // A device can go and come back while the system still lists it.
    nsd.followed["Bath"]!!.onServiceLost()
    page.shows("searching", kitchen)
    nsd.followed["Bath"]!!.onServiceUpdated(info("Bath", 81, "192.0.2.21"))
    page.shows("searching", Service("Bath", "192.0.2.21", 81), kitchen)
    page.search.onServiceLost(info("Bath"))
    page.shows("searching", kitchen)
    check(nsd.followed.keys == setOf("Kitchen"))

    // Behind another app nothing runs. On the return the last services stay until the search had its time.
    val old = page.search
    page.android.watchers.single().onActivityStopped(page.android)
    check(nsd.searches.isEmpty() && nsd.followed.isEmpty() && Handler.timers.isEmpty())
    old.onServiceFound(info("Late"))
    page.android.watchers.single().onActivityStarted(page.android)
    page.unchanged()
    page.search.onServiceFound(info("Hall"))
    nsd.followed["Hall"]!!.onServiceUpdated(info("Hall", 80, "192.0.2.22"))
    page.shows("searching", Service("Hall", "192.0.2.22", 80), kitchen)
    Handler.pass(5_000)
    page.shows("searching", Service("Hall", "192.0.2.22", 80))
    page.leave()
}

private fun withoutANetwork() {
    val page = Page(home(NetworkCapabilities.TRANSPORT_CELLULAR))
    page.shows("unavailable")
    val (request, watcher) = page.android.connectivity.callbacks.single()
    check(request.transports == setOf(NetworkCapabilities.TRANSPORT_WIFI, NetworkCapabilities.TRANSPORT_ETHERNET))
    // A phone that shares its connection has no such network and still finds a device.
    page.search.onServiceFound(info("Guest"))
    page.android.nsd.followed["Guest"]!!.onServiceUpdated(info("Guest", 80, "192.0.2.43"))
    page.shows("searching", Service("Guest", "192.0.2.43", 80))

    val wifi = Network()
    val before = page.search
    watcher.onAvailable(wifi)
    check(page.search !== before) { "a new network needs a new search" }
    watcher.onLost(wifi)
    page.shows("unavailable")
    page.leave()
}

private fun aSearchThatDoesNotStart() {
    val page = Page(home())
    page.shows("searching")
    val failed = page.search
    page.android.nsd.searches.clear()
    failed.onStartDiscoveryFailed(TYPE, 0)
    check(page.android.nsd.searches.isEmpty())
    Handler.pass(1_000)
    check(page.search !== failed)
    page.leave()
}

/** One question at a time, again after ten seconds. */
private fun beforeAndroid14() {
    Build.VERSION.SDK_INT = 29
    val page = Page(home())
    val android = page.android
    page.shows("searching")
    check(android.wifi.held == 1 && android.nsd.followed.isEmpty())
    for (name in listOf("Kitchen", "Bath", "Hall")) page.search.onServiceFound(info(name))
    fun asked(client: NsdManager, name: String): NsdManager.ResolveListener =
        client.questions.single().also { check(it.first == name) { "asked for ${it.first}" } }.second
    fun answer(client: NsdManager, info: NsdServiceInfo) {
        val question = asked(client, info.serviceName)
        client.questions.clear()
        question.onServiceResolved(info)
    }
    val kitchen = Service("Kitchen", "192.0.2.20", 80)
    val bath = Service("Bath", "192.0.2.21", 80)
    answer(android.nsd, info("Kitchen", 80, "192.0.2.20"))
    page.shows("searching", kitchen)
    answer(android.nsd, info("Bath", 80, "192.0.2.21"))
    page.shows("searching", bath, kitchen)

    // This one left without a word, and the system keeps the question.
    val open = asked(android.nsd, "Hall")
    Handler.pass(10_000)
    check(asked(android.nsd, "Hall") === open)
    Handler.pass(5_000)
    val second = android.others.single().nsd
    val moved = Service("Kitchen", "192.0.2.30", 81)
    answer(second, info("Kitchen", 81, "192.0.2.30"))
    page.shows("searching", bath, moved)
    asked(second, "Bath")
    Handler.pass(5_000)
    page.shows("searching", moved)
    // The device is back.
    open.onServiceResolved(info("Hall", 80, "192.0.2.22"))
    page.shows("searching", Service("Hall", "192.0.2.22", 80), moved)
    page.search.onServiceLost(info("Hall"))
    page.shows("searching", moved)

    // The app returns while a question is open, and so does a page that starts with the first client.
    Handler.pass(10_000)
    asked(android.others[1].nsd, "Kitchen")
    android.watchers.single().run { onActivityStopped(android); onActivityStarted(android) }
    page.search.onServiceFound(info("Kitchen"))
    Handler.pass(1_000)
    answer(android.others[2].nsd, info("Kitchen", 80, "192.0.2.20"))
    page.shows("searching", kitchen)
    page.leave()
    val next = Page(android)
    next.shows("searching")
    next.search.onServiceFound(info("Kitchen"))
    Handler.pass(1_000)
    answer(android.others[3].nsd, info("Kitchen", 80, "192.0.2.20"))
    next.shows("searching", kitchen)
    next.leave()
    Build.VERSION.SDK_INT = 36
}

private fun withoutPermission() {
    Build.VERSION.SDK_INT = 37
    val page = Page(home().also { it.operations.allowed = false })
    page.shows("denied")
    page.leave()
    val allowed = Page(home())
    allowed.shows("searching")
    allowed.leave()
    Build.VERSION.SDK_INT = 36
}

fun main() {
    onAndroid14AndLater()
    withoutANetwork()
    aSearchThatDoesNotStart()
    beforeAndroid14()
    withoutPermission()
}
