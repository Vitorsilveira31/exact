package android.net.nsd

import java.net.InetAddress
import java.util.concurrent.Executor

class NsdServiceInfo(val serviceName: String) {
    var host: InetAddress? = null
    var hostAddresses: List<InetAddress> = emptyList()
    var port = 0
    var attributes: Map<String, ByteArray?> = emptyMap()
        set(values) { field = Walked(values) }
}

/** Like the system's `ArrayMap`, whose entries refuse to be copied. */
private class Walked(private val source: Map<String, ByteArray?>) : Map<String, ByteArray?> by source {
    override val entries = object : java.util.AbstractSet<Map.Entry<String, ByteArray?>>() {
        override val size get() = source.size
        override fun iterator() = source.entries.toMutableSet().iterator()
        override fun <T> toArray(room: Array<T>): Array<T> = throw UnsupportedOperationException()
    }
}

/** The test makes the system's calls itself. */
class NsdManager {
    companion object {
        const val PROTOCOL_DNS_SD = 1
        const val FAILURE_ALREADY_ACTIVE = 3
    }

    interface DiscoveryListener {
        fun onStartDiscoveryFailed(type: String, code: Int)
        fun onStopDiscoveryFailed(type: String, code: Int)
        fun onDiscoveryStarted(type: String)
        fun onDiscoveryStopped(type: String)
        fun onServiceFound(service: NsdServiceInfo)
        fun onServiceLost(service: NsdServiceInfo)
    }

    interface ResolveListener {
        fun onResolveFailed(service: NsdServiceInfo, code: Int)
        fun onServiceResolved(service: NsdServiceInfo)
    }

    interface ServiceInfoCallback {
        fun onServiceInfoCallbackRegistrationFailed(code: Int)
        fun onServiceUpdated(service: NsdServiceInfo)
        fun onServiceLost()
        fun onServiceInfoCallbackUnregistered()
    }

    val searches = mutableListOf<Pair<String, DiscoveryListener>>()
    val questions = mutableListOf<Pair<String, ResolveListener>>()
    val followed = LinkedHashMap<String, ServiceInfoCallback>()

    fun discoverServices(type: String, protocol: Int, listener: DiscoveryListener) { searches.add(type to listener) }
    fun stopServiceDiscovery(listener: DiscoveryListener) { require(searches.removeAll { it.second === listener }) }
    /** A client has one open question. */
    fun resolveService(service: NsdServiceInfo, listener: ResolveListener) {
        if (questions.isEmpty()) questions.add(service.serviceName to listener)
        else listener.onResolveFailed(service, FAILURE_ALREADY_ACTIVE)
    }
    fun registerServiceInfoCallback(service: NsdServiceInfo, executor: Executor, callback: ServiceInfoCallback) {
        check(followed.put(service.serviceName, callback) == null)
    }
    fun unregisterServiceInfoCallback(callback: ServiceInfoCallback) { check(followed.values.remove(callback)) }
}
