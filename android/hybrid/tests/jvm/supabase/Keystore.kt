package android.security.keystore

import java.io.InputStream
import java.io.OutputStream
import java.security.Key
import java.security.KeyStoreSpi
import java.security.Provider
import java.security.SecureRandom
import java.security.cert.Certificate
import java.security.spec.AlgorithmParameterSpec
import java.util.Collections
import java.util.Date
import javax.crypto.KeyGeneratorSpi
import javax.crypto.SecretKey
import javax.crypto.spec.SecretKeySpec

class KeyGenParameterSpec private constructor(val alias: String) : AlgorithmParameterSpec {
    class Builder(private val alias: String, purposes: Int) {
        fun setBlockModes(vararg modes: String) = this
        fun setEncryptionPaddings(vararg paddings: String) = this
        fun setKeySize(bits: Int) = apply { check(bits == 256) }
        fun build() = KeyGenParameterSpec(alias)
    }
}

/** The device's keys, which outlive a launch of the app. */
object DeviceKeys : Provider("AndroidKeyStore", 1.0, "Test keys") {
    private fun readResolve(): Any = DeviceKeys
    var generated = 0
        private set
    val made = mutableMapOf<String, SecretKey>()

    init {
        put("KeyStore.AndroidKeyStore", Store::class.java.name)
        put("KeyGenerator.AES", Generator::class.java.name)
    }

    class Generator : KeyGeneratorSpi() {
        private lateinit var alias: String
        override fun engineInit(random: SecureRandom?) = error("No alias")
        override fun engineInit(bits: Int, random: SecureRandom?) = error("No alias")
        override fun engineInit(spec: AlgorithmParameterSpec, random: SecureRandom?) {
            alias = (spec as KeyGenParameterSpec).alias
        }
        override fun engineGenerateKey(): SecretKey =
            SecretKeySpec(ByteArray(32).also(SecureRandom()::nextBytes), "AES").also {
                generated++
                made[alias] = it
            }
    }

    class Store : KeyStoreSpi() {
        override fun engineLoad(input: InputStream?, password: CharArray?) = Unit
        override fun engineGetKey(alias: String, password: CharArray?): Key? = made[alias]
        override fun engineContainsAlias(alias: String) = alias in made
        override fun engineIsKeyEntry(alias: String) = alias in made
        override fun engineAliases() = Collections.enumeration(made.keys)
        override fun engineSize() = made.size
        override fun engineDeleteEntry(alias: String) { made.remove(alias) }
        override fun engineIsCertificateEntry(alias: String) = false
        override fun engineGetCertificate(alias: String): Certificate? = null
        override fun engineGetCertificateAlias(certificate: Certificate): String? = null
        override fun engineGetCertificateChain(alias: String): Array<Certificate>? = null
        override fun engineGetCreationDate(alias: String): Date? = null
        override fun engineSetCertificateEntry(alias: String, certificate: Certificate) = error("Unused")
        override fun engineSetKeyEntry(alias: String, key: ByteArray, chain: Array<Certificate>?) = error("Unused")
        override fun engineSetKeyEntry(alias: String, key: Key, password: CharArray?, chain: Array<Certificate>?) =
            error("Unused")
        override fun engineStore(output: OutputStream?, password: CharArray?) = error("Unused")
    }
}
