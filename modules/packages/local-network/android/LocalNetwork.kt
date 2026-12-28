package exact.modules.exact_local_network

import android.app.Activity
import android.app.AppOpsManager
import android.app.Application
import android.content.Context
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.NetworkRequest
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.net.wifi.WifiManager
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.Process
import exact.android.ExactModuleContext
import java.net.Inet4Address
import java.net.Inet6Address
import java.net.InetAddress
import java.nio.ByteBuffer
import java.util.TreeMap
import kotlin.coroutines.Continuation
import kotlin.coroutines.resume
import kotlin.coroutines.suspendCoroutine

/** How long a new search keeps the services of the last one that it has not found yet. */
private const val FORGET_MS = 5_000L
private const val RETRY_MS = 1_000L
private const val ANSWER_MS = 5_000L
private const val ASK_AGAIN_MS = 10_000L
private const val PERMISSION = "android.permission.ACCESS_LOCAL_NETWORK"

/** Follows the services of [type] while the page reads them, on the main thread. */
internal suspend fun nearbyServices(
    context: ExactModuleContext,
    type: String,
    emit: suspend (NearbyServices) -> Unit,
): NearbyServices {
    suspendCoroutine { turn -> Handler(Looper.getMainLooper()).post { turn.resume(Unit) } }
    var open = true
    var waiting: Continuation<Unit>? = null
    fun wake() {
        val reader = waiting
        waiting = null
        reader?.resume(Unit)
    }
    val search = NearbySearch(context.androidContext as Activity, type, ::wake)
    var sent: NearbyServices? = null
    try {
        context.onStop {
            open = false
            wake()
        }
        search.open(context.stopped)
        while (open) {
            val next = search.answer
            if (next == null || next == sent) {
                suspendCoroutine { waiting = it }
            } else {
                sent = next
                emit(next)
            }
        }
    } finally {
        search.close()
    }
    return checkNotNull(sent) { "The search ended before its first answer" }
}

/**
 * One search. It rests while the activity is stopped. The system calls back on threads of its own, so
 * each call moves to the main one.
 */
@Suppress("DEPRECATION")
private class NearbySearch(
    private val activity: Activity,
    private val type: String,
    private val changed: () -> Unit,
) : ConnectivityManager.NetworkCallback(), Application.ActivityLifecycleCallbacks {
    private val main = Handler(Looper.getMainLooper())
    private val nsd = activity.getSystemService(NsdManager::class.java)
    /** Where the resolver asks. The app shares the first client, and an open question blocks it until the answer. */
    private var resolving = nsd
    private val connectivity = activity.getSystemService(ConnectivityManager::class.java)
    private val networks = HashSet<Network>()
    private val found = TreeMap<String, NearbyService>()
    /** Found by the search before this one, and not yet by this one. */
    private val unseen = HashSet<String>()
    private val forget = Runnable {
        found.keys.removeAll(unseen)
        unseen.clear()
        publish()
    }
    private var running: Discovery? = null
    private var lock: WifiManager.MulticastLock? = null
    var answer: NearbyServices? = null
        private set

    fun open(stopped: Boolean) {
        activity.registerActivityLifecycleCallbacks(this)
        if (!stopped) resume()
    }

    fun close() {
        activity.unregisterActivityLifecycleCallbacks(this)
        rest()
    }

    private fun resume() {
        if (running != null) return
        val transports = intArrayOf(NetworkCapabilities.TRANSPORT_WIFI, NetworkCapabilities.TRANSPORT_ETHERNET)
        networks.clear()
        connectivity.allNetworks.filterTo(networks) {
            val link = connectivity.getNetworkCapabilities(it)
            link != null && transports.any(link::hasTransport)
        }
        val request = NetworkRequest.Builder()
        for (transport in transports) request.addTransportType(transport)
        connectivity.registerNetworkCallback(request.build(), this)
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            val wifi = activity.applicationContext.getSystemService(WifiManager::class.java)
            lock = wifi?.createMulticastLock("exact")?.apply { acquire() }
        }
        search()
    }

    private fun rest() {
        val last = running ?: return
        running = null
        last.stop()
        connectivity.unregisterNetworkCallback(this)
        main.removeCallbacksAndMessages(null)
        lock?.release()
        lock = null
    }

    private fun search() {
        running?.stop()
        // A phone that shares its connection has no network here and finds the devices that use it.
        if (networks.isEmpty()) found.clear()
        unseen.addAll(found.keys)
        running = Discovery().also { it.start() }
        main.removeCallbacks(forget)
        main.postDelayed(forget, FORGET_MS)
        publish()
    }

    /** An app for Android 16 keeps the permission in name when a person takes it away, so this asks for its use. */
    private fun refused(): Boolean {
        if (Build.VERSION.SDK_INT < 37) return false
        val operations = activity.getSystemService(AppOpsManager::class.java)
        val use = checkNotNull(AppOpsManager.permissionToOp(PERMISSION))
        return operations.unsafeCheckOpNoThrow(use, Process.myUid(), activity.packageName) != AppOpsManager.MODE_ALLOWED
    }

    private fun publish() {
        val status = when {
            refused() -> "denied"
            networks.isEmpty() && found.isEmpty() -> "unavailable"
            else -> "searching"
        }
        answer = NearbyServices(status = status, services = found.values.toList())
        changed()
    }

    private fun known(name: String, addresses: List<InetAddress>, info: NsdServiceInfo) {
        // A URL cannot carry a link-local IPv6 address: it needs the name of the interface beside it.
        val reachable = addresses.filter { it is Inet4Address || !it.isLinkLocalAddress }
        val host = reachable.minByOrNull { if (it is Inet4Address) 0 else 1 } ?: return
        val address = host.hostAddress ?: return
        // The entries of this map can be walked, but not copied to sort them.
        val txt = info.attributes.mapNotNull { (key, bytes) ->
            // A value can be bytes that are no text.
            val value = runCatching { Charsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(bytes ?: ByteArray(0))) }
            value.getOrNull()?.let { NearbyServiceText(key = key, value = it.toString()) }
        }.sortedBy { it.key }
        unseen.remove(name)
        found[name] = NearbyService(
            name = name,
            host = if (host is Inet6Address) "[$address]" else address,
            port = info.port.toLong(),
            txt = txt,
        )
        publish()
    }

    private fun resolveElsewhere() {
        val context = activity.createConfigurationContext(activity.resources.configuration)
        resolving = context.getSystemService(NsdManager::class.java)
    }

    private fun gone(name: String) {
        unseen.remove(name)
        if (found.remove(name) != null) publish()
    }

    override fun onAvailable(network: Network) {
        main.post { if (running != null && networks.add(network)) search() }
    }

    override fun onLost(network: Network) {
        main.post { if (running != null && networks.remove(network)) search() }
    }

    override fun onActivityStarted(activity: Activity) {
        if (activity === this.activity) resume()
    }

    override fun onActivityStopped(activity: Activity) {
        if (activity === this.activity) rest()
    }

    override fun onActivityCreated(activity: Activity, state: Bundle?) = Unit
    override fun onActivityResumed(activity: Activity) = Unit
    override fun onActivityPaused(activity: Activity) = Unit
    override fun onActivitySaveInstanceState(activity: Activity, state: Bundle) = Unit
    override fun onActivityDestroyed(activity: Activity) = Unit

    private inner class Discovery : NsdManager.DiscoveryListener {
        private val followers = HashMap<String, Follower>()
        private val resolver = Resolver()

        fun start() = nsd.discoverServices(type, NsdManager.PROTOCOL_DNS_SD, this)

        fun stop() {
            // A search that did not start has nothing to stop.
            runCatching { nsd.stopServiceDiscovery(this) }
            for (follower in followers.values) follower.stop()
            resolver.stop()
        }

        /** Drops a call that arrives after [stop]. */
        private fun here(task: () -> Unit) {
            main.post { if (running === this) task() }
        }

        override fun onServiceFound(service: NsdServiceInfo) = here {
            val name = service.serviceName
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
                resolver.add(name, service)
            } else if (name !in followers) {
                followers[name] = Follower(name).also { it.start(service) }
            }
        }

        override fun onServiceLost(service: NsdServiceInfo) = here {
            val name = service.serviceName
            resolver.remove(name)
            followers.remove(name)?.stop()
            gone(name)
        }

        override fun onStartDiscoveryFailed(type: String, code: Int) = here {
            main.postDelayed({ if (running === this) search() }, RETRY_MS)
        }

        override fun onStopDiscoveryFailed(type: String, code: Int) = Unit
        override fun onDiscoveryStarted(type: String) = Unit
        override fun onDiscoveryStopped(type: String) = Unit

        /** Android 14 and later report each change of a service. */
        private inner class Follower(private val name: String) : NsdManager.ServiceInfoCallback {
            private var registered = true

            fun start(service: NsdServiceInfo) = nsd.registerServiceInfoCallback(service, activity.mainExecutor, this)

            fun stop() {
                if (registered) nsd.unregisterServiceInfoCallback(this)
                registered = false
            }

            override fun onServiceUpdated(service: NsdServiceInfo) {
                if (registered) known(name, service.hostAddresses, service)
            }

            override fun onServiceLost() {
                if (registered) gone(name)
            }

            override fun onServiceInfoCallbackRegistrationFailed(code: Int) {
                registered = false
                followers.remove(name)
            }

            override fun onServiceInfoCallbackUnregistered() = Unit
        }

        /**
         * Before Android 14 the system reports no change of a service, so each one is asked for again.
         * An app has one open question at a time, and a device that left without a word never answers.
         */
        private inner class Resolver {
            private val services = HashMap<String, NsdServiceInfo>()
            private val due = LinkedHashSet<String>()
            private var asked: Question? = null

            fun add(name: String, service: NsdServiceInfo) {
                if (name in services) return
                services[name] = service
                due.add(name)
                next()
            }

            fun remove(name: String) {
                services.remove(name)
                due.remove(name)
            }

            fun stop() {
                services.clear()
                due.clear()
                asked?.let(main::removeCallbacks)
            }

            private fun next() {
                if (asked != null) return
                val name = due.firstOrNull() ?: return
                due.remove(name)
                val question = Question(name, services.getValue(name))
                asked = question
                main.postDelayed(question, ANSWER_MS)
                resolving.resolveService(question.service, question)
            }

            private inner class Question(
                private val name: String,
                val service: NsdServiceInfo,
            ) : NsdManager.ResolveListener, Runnable {
                /** The question stays open until the device returns. */
                override fun run() {
                    resolveElsewhere()
                    if (services[name] === service) gone(name)
                    close()
                }

                private fun close() {
                    if (asked !== this) return
                    asked = null
                    next()
                }

                private fun repeat(delay: Long) {
                    main.removeCallbacks(this)
                    main.postDelayed({
                        if (services[name] === service) {
                            due.add(name)
                            next()
                        }
                    }, delay)
                    close()
                }

                override fun onServiceResolved(service: NsdServiceInfo) = here {
                    if (services[name] === this.service) known(name, listOfNotNull(service.host), service)
                    repeat(ASK_AGAIN_MS)
                }

                override fun onResolveFailed(service: NsdServiceInfo, code: Int) = here {
                    // The open question is one of another search, or of a device that is gone.
                    if (code == NsdManager.FAILURE_ALREADY_ACTIVE) resolveElsewhere()
                    repeat(RETRY_MS)
                }
            }
        }
    }
}
