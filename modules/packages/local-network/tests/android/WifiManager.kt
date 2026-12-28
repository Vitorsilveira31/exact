package android.net.wifi

class WifiManager {
    var held = 0
    inner class MulticastLock {
        fun acquire() { held++ }
        fun release() { held-- }
    }
    fun createMulticastLock(tag: String) = MulticastLock()
}
