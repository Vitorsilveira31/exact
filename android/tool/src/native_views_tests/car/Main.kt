import android.content.Intent
import android.content.pm.ApplicationInfo
import android.content.pm.PackageManager
import android.os.Binder
import android.os.IBinder
import android.os.Parcel
import androidx.car.app.validation.HostValidator
import com.example.charge.ChargeCarService
import com.example.charge.sessions

private const val AUTO = "com.google.android.projection.gearhead"
private const val SIGNER = "fdb00c43dbde8b51cb312aa81d3b5fa17713adb94b28f598d77f8eb89daceedf"

fun main() {
    val service = ChargeCarService()
    val binder = service.onBind(Intent())
    /** Whether the app's code ran for a caller with this package and signer. */
    fun reaches(
        name: String?,
        signer: String = "00",
        flags: Int = 0,
        to: IBinder = binder,
        uid: Int = Binder.caller + 1,
    ): Boolean {
        Binder.caller = uid
        if (name != null) {
            PackageManager.packages[Binder.caller] = name
            PackageManager.signers[name] = signer
        }
        val before = sessions
        val reply = Parcel()
        check(to.transact(1, Parcel(), reply, flags))
        val ran = sessions > before
        check((reply.refusal is SecurityException) == (!ran && flags == 0)) { "$name: ${reply.refusal}" }
        return ran
    }

    // The app itself is not a car host.
    check(!reaches("com.example.charge", uid = android.os.Process.myUid()))
    check(!reaches(null))
    check(!reaches("com.example.other"))
    check(!reaches("com.example.other", flags = IBinder.FLAG_ONEWAY))
    // The name alone is no proof, nor is the signer of another package.
    check(!reaches(AUTO))
    check(!reaches("com.example.other", SIGNER))
    check(reaches(AUTO, SIGNER))
    // Android hands the same Binder to a later caller.
    check(!reaches("com.example.other"))

    val probe = service.onBind(Intent("probe"))
    check(!reaches("com.example.probe", to = probe))
    service.onUnbind(Intent("probe"))
    check(service.unbinds == 0) { "The probe ended the host session" }

    val renderer = "com.example.renderer"
    PackageManager.permissions += HostValidator.TEMPLATE_RENDERER_PERMISSION to renderer
    check(!reaches(renderer)) { "An app on a phone can define this permission." }
    PackageManager.automotive = true
    check(reaches(renderer))
    PackageManager.automotive = false
    service.onUnbind(Intent())
    check(service.unbinds == 1)
    // Android can hand the same Binder back while another binding keeps the service alive.
    check(reaches(AUTO, SIGNER))
    service.onUnbind(Intent())
    check(service.unbinds == 2)

    val hosts = service.createHostValidator().hosts
    check(hosts.keys == setOf(AUTO, "com.google.android.apps.automotive.templates.host") && hosts.values.all { it.size == 3 })

    check(service.onStartCommand(Intent(), 0, 7) == 2 && service.stopped == listOf(7))

    val debug = ChargeCarService()
    debug.applicationInfo.flags = ApplicationInfo.FLAG_DEBUGGABLE
    check(debug.createHostValidator() === HostValidator.ALLOW_ALL_HOSTS_VALIDATOR)
    check(reaches("com.example.other", to = debug.onBind(Intent())))
    println("car passed")
}
