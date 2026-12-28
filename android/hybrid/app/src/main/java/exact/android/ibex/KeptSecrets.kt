package exact.android

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyPermanentlyInvalidatedException
import android.security.keystore.KeyProperties
import java.io.File
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

internal const val KEEPS_SECRETS = true

internal object KeptSecretsNative {
    @JvmStatic external fun install(directory: String, cipher: KeptSecretsCipher)
}

/**
 * Keeps the app's `exact:secrets` in `noBackupFilesDir`, which neither backup nor device transfer
 * copies, sealed with a key that never leaves this device's Keystore.
 */
internal fun installKeptSecrets(context: Context) {
    val directory = File(context.noBackupFilesDir, "exact.secrets")
    KeptSecretsNative.install(directory.absolutePath, KeptSecretsCipher(directory))
}

/** Seals each value with AES-GCM under the app's Keystore key, bound to its name. */
internal class KeptSecretsCipher(private val directory: File) {
    /** Only a lost key returns null. JNI reports other failures, including a bad tag, as I/O errors. */
    fun seal(seal: Boolean, name: String, data: ByteArray): ByteArray? {
        val store = KeyStore.getInstance("AndroidKeyStore").apply { load(null) }
        val cipher = try {
            val key = store.getKey(ALIAS, null) as? SecretKey
            key?.let { initialized(it, seal, data) }
        } catch (_: KeyPermanentlyInvalidatedException) {
            null
        } ?: if (seal) initialized(newKey(), true, data) else return null

        cipher.updateAAD(name.toByteArray(Charsets.UTF_8))
        if (!seal) return cipher.doFinal(data, IV_BYTES, data.size - IV_BYTES)
        val iv = cipher.iv
        check(iv.size == IV_BYTES)
        return iv + cipher.doFinal(data)
    }

    private fun initialized(key: SecretKey, seal: Boolean, data: ByteArray): Cipher {
        val cipher = Cipher.getInstance(TRANSFORMATION)
        if (seal) {
            cipher.init(Cipher.ENCRYPT_MODE, key)
        } else {
            require(data.size >= IV_BYTES + TAG_BITS / 8)
            cipher.init(Cipher.DECRYPT_MODE, key, GCMParameterSpec(TAG_BITS, data, 0, IV_BYTES))
        }
        return cipher
    }

    private fun newKey(): SecretKey {
        // The writer holds the file lease. Retire all names sealed by the lost key before
        // publishing its replacement, so other names still read as absent after this write.
        for (file in checkNotNull(directory.listFiles())) {
            if (file.name.startsWith("k-")) check(file.delete())
        }
        val spec = KeyGenParameterSpec.Builder(
            ALIAS,
            KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT,
        )
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
            .setKeySize(256)
            .build()
        return KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, "AndroidKeyStore")
            .apply { init(spec) }
            .generateKey()
    }

    private companion object {
        const val ALIAS = "exact.secrets"
        const val TRANSFORMATION = "AES/GCM/NoPadding"
        const val IV_BYTES = 12
        const val TAG_BITS = 128
    }
}
