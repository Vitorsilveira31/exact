package dev.exact.car

import android.content.Intent
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.os.Binder
import android.os.IBinder
import android.os.Parcel
import android.util.Log
import androidx.car.app.CarAppService
import androidx.car.app.validation.HostValidator

/**
 * The base of the class that `host.android.carAppService` in app.json names. Any app can bind the
 * exported service, so this class checks the caller of each transaction before the library or the
 * app sees it. The app builds its screens in `onCreateSession`.
 */
abstract class PoiCarAppService : CarAppService() {
    private val debuggable
        get() = applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE != 0

    final override fun createHostValidator(): HostValidator =
        if (debuggable) {
            HostValidator.ALLOW_ALL_HOSTS_VALIDATOR
        } else {
            val builder = HostValidator.Builder(this)
            for ((host, signers) in HOSTS) for (signer in signers) builder.addAllowedHost(host, signer)
            builder.build()
        }

    // Android shares one binding across intents that match by filter, ignoring extras.
    // The library can share one session across several different bindings.
    private val bindings = mutableMapOf<Intent.FilterComparison, IBinder>()

    final override fun onBind(intent: Intent): IBinder =
        if (debuggable) super.onBind(intent) else Gate(intent)

    private fun bindHost(intent: Intent): IBinder = synchronized(bindings) {
        bindings.getOrPut(Intent.FilterComparison(intent)) { super.onBind(intent) }
    }

    final override fun onUnbind(intent: Intent): Boolean = synchronized(bindings) {
        if (debuggable || bindings.remove(Intent.FilterComparison(intent)) != null) {
            super.onUnbind(intent)
        } else {
            false
        }
    }

    /** Another app can start an exported service too, and no car host does. */
    final override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        stopSelf(startId)
        return START_NOT_STICKY
    }

    /** Runs for every caller. Set the app's state up in `onCreateSession`. */
    final override fun onCreate() = super.onCreate()

    /** Android knows the caller only during a transaction, and gives one Binder to several callers. */
    private inner class Gate(private val intent: Intent) : Binder() {
        override fun onTransact(code: Int, data: Parcel, reply: Parcel?, flags: Int): Boolean {
            val uid = getCallingUid()
            if (packageManager.getPackagesForUid(uid).orEmpty().any(::isCarHost)) {
                return bindHost(intent).transact(code, data, reply, flags)
            }
            Log.w("ExactCar", "Refused UID $uid, which is not a car host.")
            if (flags and FLAG_ONEWAY == 0) {
                reply?.writeException(SecurityException("UID $uid is not a car host."))
            }
            return true
        }
    }

    private fun isCarHost(name: String): Boolean {
        val signed = HOSTS[name].orEmpty().any {
            val digest = it.chunked(2) { byte -> byte.toString().toInt(16).toByte() }.toByteArray()
            packageManager.hasSigningCertificate(name, digest, PackageManager.CERT_INPUT_SHA256)
        }
        // Only a car's system defines this permission. On a phone, any app could define it.
        return signed || packageManager.hasSystemFeature(PackageManager.FEATURE_AUTOMOTIVE) &&
            packageManager.checkPermission(HostValidator.TEMPLATE_RENDERER_PERMISSION, name) ==
            PackageManager.PERMISSION_GRANTED
    }
}

/**
 * The hosts of Android Auto and Android Automotive OS with the SHA-256 of their signers, from
 * `hosts_allowlist_sample` in androidx.car.app:app 1.8.0. The resource itself could be overlaid by
 * another library.
 */
private val HOSTS = mapOf(
    "com.google.android.projection.gearhead" to listOf(
        "fdb00c43dbde8b51cb312aa81d3b5fa17713adb94b28f598d77f8eb89daceedf",
        "70811a3eacfd2e83e18da9bfede52df16ce91f2e69a44d21f18ab66991130771",
        "1975b2f17177bc89a5dff31f9e64a6cae281a53dc1d1d59b1d147fe1c82afa00",
    ),
    "com.google.android.apps.automotive.templates.host" to listOf(
        "c241ffbc8e287c4e9a4ad19632ba1b1351ad361d5177b7d7b29859bd2b7fc631",
        "dd66deaf312d8daec7adbe85a218ecc8c64f3b152f9b5998d5b29300c2623f61",
        "50e603d333c6049a37bd751375d08f3bd0abebd33facd30bd17b64b89658b421",
    ),
)
