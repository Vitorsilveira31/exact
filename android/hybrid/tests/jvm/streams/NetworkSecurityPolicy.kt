package android.security

/** The policy of an app that permits cleartext traffic to every host but `secure.test`. */
class NetworkSecurityPolicy private constructor() {
    fun isCleartextTrafficPermitted(host: String) = host != "secure.test"

    companion object {
        @JvmStatic fun getInstance() = NetworkSecurityPolicy()
    }
}
