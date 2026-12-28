package androidx.car.app.validation

class HostValidator(val hosts: Map<String, List<String>>) {
    class Builder(@Suppress("unused") context: Any) {
        private val hosts = mutableMapOf<String, List<String>>()
        fun addAllowedHost(name: String, signer: String) = apply { hosts[name] = hosts[name].orEmpty() + signer }
        fun build() = HostValidator(hosts)
    }

    companion object {
        @JvmField val ALLOW_ALL_HOSTS_VALIDATOR = HostValidator(emptyMap())
        const val TEMPLATE_RENDERER_PERMISSION = "android.car.permission.TEMPLATE_RENDERER"
    }
}
