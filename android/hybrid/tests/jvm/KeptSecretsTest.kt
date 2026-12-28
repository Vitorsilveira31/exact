package exact.android

import android.security.keystore.DeviceKeys
import java.io.File
import java.lang.reflect.InvocationTargetException
import java.nio.file.Files
import java.security.Security
import javax.crypto.AEADBadTagException
import javax.crypto.Cipher
import javax.crypto.spec.GCMParameterSpec

/**
 * Seals and opens kept secrets with the AES-GCM cipher, under a stand-in for the device's
 * Keystore. `main` runs every case against [KeptSecretsCipher], then against each seeded copy
 * named in its arguments, which the runner compiled into a package of that name and which must
 * each fail a case.
 */
object KeptSecretsTest {
    private const val IV_BYTES = 12
    private const val OVERHEAD = IV_BYTES + 16

    // A round trip alone accepts any encoding shared by seal and open.
    private fun opensWithUtf8(sealed: ByteArray, value: ByteArray): Boolean {
        val cipher = Cipher.getInstance("AES/GCM/NoPadding")
        val params = GCMParameterSpec(128, sealed, 0, IV_BYTES)
        cipher.init(Cipher.DECRYPT_MODE, DeviceKeys.made.getValue("exact.secrets"), params)
        cipher.updateAAD("clés".encodeToByteArray())
        return try {
            cipher.doFinal(sealed, IV_BYTES, sealed.size - IV_BYTES).contentEquals(value)
        } catch (_: AEADBadTagException) {
            false
        }
    }

    /** What one call of the cipher gave: bytes, null for a lost key, or a failure. */
    private sealed interface Answer {
        data class Bytes(val bytes: ByteArray) : Answer
        data object Lost : Answer
        data class Failed(val cause: Throwable) : Answer
    }

    /** Ciphers compiled into [pkg], each over the store folder [directory]. */
    private class Copy(private val pkg: String, private val directory: File) {
        fun cipher(): Any = Class.forName("$pkg.KeptSecretsCipher")
            .getDeclaredConstructor(File::class.java)
            .apply { isAccessible = true }
            .newInstance(directory)

        fun seal(cipher: Any, name: String, data: ByteArray) = call(cipher, true, name, data)
        fun open(cipher: Any, name: String, data: ByteArray) = call(cipher, false, name, data)

        private fun call(cipher: Any, seal: Boolean, name: String, data: ByteArray): Answer = try {
            val method = cipher.javaClass.methods.single { it.name == "seal" }
            when (val bytes = method.invoke(cipher, seal, name, data)) {
                null -> Answer.Lost
                else -> Answer.Bytes(bytes as ByteArray)
            }
        } catch (e: InvocationTargetException) {
            Answer.Failed(e.cause ?: e)
        }
    }

    private fun Answer.bytes() = (this as? Answer.Bytes)?.bytes
    private fun Answer.holds(value: ByteArray) = bytes()?.contentEquals(value) == true

    private fun failures(pkg: String): List<String> {
        val directory = Files.createTempDirectory("exact-secrets").toFile()
        try {
            return cases(Copy(pkg, directory), directory)
        } catch (e: ReflectiveOperationException) {
            return listOf("threw ${e.cause ?: e}")
        } finally {
            directory.deleteRecursively()
        }
    }

    private fun cases(copy: Copy, directory: File): List<String> {
        DeviceKeys.made.clear()
        val before = DeviceKeys.generated
        val failed = mutableListOf<String>()
        fun check(case: String, holds: Boolean) {
            if (!holds) failed += case
        }
        val value = "otpauth-key".toByteArray()
        val cipher = copy.cipher()
        val sealed = copy.seal(cipher, "totp.entries", value).bytes() ?: return listOf("seal")
        check("size", sealed.size == value.size + OVERHEAD)
        check("hidden", !String(sealed, Charsets.ISO_8859_1).contains("otpauth-key"))
        check("roundtrip", copy.open(cipher, "totp.entries", sealed).holds(value))
        val again = copy.seal(cipher, "totp.entries", value).bytes()
        val nextIv = again?.copyOf(IV_BYTES)
        check("fresh-iv", nextIv != null && !nextIv.contentEquals(sealed.copyOf(IV_BYTES)))
        check("bound-name", copy.open(cipher, "totp.backup", sealed) is Answer.Failed)
        val accented = copy.seal(cipher, "clés", value).bytes()
        check("accented-name", accented != null && copy.open(cipher, "clés", accented).holds(value))
        check("utf8-name", accented != null && opensWithUtf8(accented, value))
        for (index in listOf(0, 11, 12, sealed.size - 1)) {
            val tampered = sealed.copyOf().also { it[index] = (it[index].toInt() xor 1).toByte() }
            check("tamper-$index", copy.open(cipher, "totp.entries", tampered) is Answer.Failed)
        }
        val short = sealed.copyOf(OVERHEAD - 1)
        check("short", copy.open(cipher, "totp.entries", short) is Answer.Failed)
        val empty = copy.seal(cipher, "empty", ByteArray(0)).bytes()
        val opened = empty?.let { copy.open(cipher, "empty", it).bytes() }
        check("empty", empty?.size == OVERHEAD && opened?.size == 0)
        val large = ByteArray(64 * 1024) { it.toByte() }
        val sealedLarge = copy.seal(cipher, "large", large).bytes()
        check("large", sealedLarge != null && copy.open(cipher, "large", sealedLarge).holds(large))
        check("relaunch", copy.open(copy.cipher(), "totp.entries", sealed).holds(value))
        check("one-key", DeviceKeys.generated == before + 1)

        // A restore to another device, or cleared app data, leaves files without their key.
        val names = listOf("k-totp.entries", "k-other").map { File(directory, it) }
        names.forEach { it.writeBytes(sealed) }
        val lease = File(directory, ".lease").apply { writeText("") }
        DeviceKeys.made.clear()
        val relaunched = copy.cipher()
        check("lost-reads-absent", copy.open(relaunched, "totp.entries", sealed) == Answer.Lost)
        val intact = names.all { it.isFile && it.readBytes().contentEquals(sealed) }
        check("lost-keeps-files", intact && lease.exists() && DeviceKeys.made.isEmpty())
        val resealed = copy.seal(relaunched, "totp.entries", value).bytes()
        check("lost-new-key", resealed != null && DeviceKeys.generated == before + 2)
        check("lost-retires-names", names.none(File::exists))
        check("lost-keeps-lease", lease.exists())
        check("lost-old-refused", copy.open(relaunched, "totp.entries", sealed) is Answer.Failed)
        val reopened = resealed?.let { copy.open(relaunched, "totp.entries", it) }
        check("lost-new-opens", reopened?.holds(value) == true)

        Security.removeProvider(DeviceKeys.name)
        try {
            check("no-keystore", copy.seal(copy.cipher(), "totp.entries", value) is Answer.Failed)
        } finally {
            Security.addProvider(DeviceKeys)
        }
        return failed
    }

    @JvmStatic
    fun main(args: Array<String>) {
        Security.addProvider(DeviceKeys)
        val failed = failures("exact.android")
        check(failed.isEmpty()) { "KeptSecretsCipher failed: $failed" }
        for ((seed, expected) in args.toList().chunked(2)) {
            val failures = failures("exact.android.$seed")
            check(expected in failures) { "seed $seed should fail $expected, got $failures" }
        }
        println("KeptSecretsTest passed; refused ${args.size / 2} seeds")
    }
}
