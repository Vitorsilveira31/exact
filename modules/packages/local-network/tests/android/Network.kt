package android.net

class Network

class NetworkCapabilities(private val transport: Int) {
    companion object {
        const val TRANSPORT_CELLULAR = 0
        const val TRANSPORT_WIFI = 1
        const val TRANSPORT_ETHERNET = 3
    }

    fun hasTransport(type: Int) = type == transport
}

class NetworkRequest(val transports: Set<Int>) {
    class Builder {
        private val transports = mutableSetOf<Int>()
        fun addTransportType(type: Int) = apply { transports.add(type) }
        fun build() = NetworkRequest(transports)
    }
}

class ConnectivityManager {
    open class NetworkCallback {
        open fun onAvailable(network: Network) = Unit
        open fun onLost(network: Network) = Unit
    }

    val networks = LinkedHashMap<Network, NetworkCapabilities>()
    val allNetworks get() = networks.keys.toTypedArray()
    val callbacks = mutableListOf<Pair<NetworkRequest, NetworkCallback>>()

    fun getNetworkCapabilities(network: Network) = networks[network]
    fun registerNetworkCallback(request: NetworkRequest, callback: NetworkCallback) { callbacks.add(request to callback) }
    fun unregisterNetworkCallback(callback: NetworkCallback) { check(callbacks.removeAll { it.second === callback }) }
}
