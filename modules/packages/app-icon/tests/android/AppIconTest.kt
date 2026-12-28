package exact.android

import android.app.Activity
import android.content.ComponentName
import android.content.Intent
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import exact.modules.exact_app_icon.LauncherActivity
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/app-icon"
private const val OWN = "exact.android.AppIcon"
private val calls = GeneratedLocalCalls()

private data class Icons(val available: Boolean, val icon: String?, val icons: List<String>)

private fun call(activity: Activity, name: String, arguments: ByteArray): Result<Icons> {
    var reply: Result<ByteArray>? = null
    suspend {
        calls.invoke(ExactModuleContext(androidContext = activity), ID, name, arguments) { _, _, _, _ -> error("view") }
    }.startCoroutine(Continuation(EmptyCoroutineContext) { reply = it })
    return checkNotNull(reply).mapCatching { bytes ->
        val value = Arguments(bytes)
        value.record(3) { Icons(value.boolean(), value.option(value::text), value.list(9, value::text)) }.also { value.end() }
    }
}

private fun read(activity: Activity) = call(activity, "appIcon", Answer().apply { list(emptyList<Unit>(), 1) {} }.finish()).getOrThrow()

private fun choose(activity: Activity, icon: String?) =
    call(activity, "setAppIcon", Answer().apply { list(listOf(Unit), 1) { record(1) { option(icon, ::text) } } }.finish())

private fun same(actual: Any?, expected: Any?) = check(actual == expected) { "expected $expected, got $actual" }

fun main() {
    same(calls.presentation(ID, "setAppIcon"), emptySet<String>())
    val names = listOf("paper", "Night")
    val activity = Activity()
    val launcher = activity.packageManager
    same(read(activity), Icons(true, null, names))
    for ((icon, alias) in listOf("paper" to "$OWN.paper", "Night" to "$OWN.Night", "Night" to "$OWN.Night", null to OWN)) {
        same(choose(activity, icon).getOrThrow(), Icons(true, icon, names))
        same(launcher.shown, setOf(alias))
        same(read(activity).icon, icon)
    }
    choose(activity, "paper").getOrThrow()
    // A retired name is as unknown as one that no release had.
    for (icon in listOf("linen", "night", "")) check(choose(activity, icon).exceptionOrNull() is IllegalArgumentException) { icon }
    same(launcher.shown, setOf("$OWN.paper"))

    // A tap of the launcher icon keeps what Firebase adds, and does not change a chosen icon.
    fun start(prepare: LauncherActivity.() -> Unit) = LauncherActivity().apply {
        intent = Intent("main").setPackage("dev.exact.appicon").addFlags(0x200000)
        intent.extras["navigate"] = "/orders/7"
        prepare()
        onCreate(null)
        check(finished) { "an activity without a window stays open" }
        val app = started.single()
        same(app.target, "exact.android.ExactActivity")
        same(app.action to app.extras.toMap(), "main" to mapOf("navigate" to "/orders/7"))
        same(app.flags to app.only, 0x10200000 to null)
    }.packageManager.shown
    same(start {}, setOf(OWN))
    same(start { choose(this, "paper").getOrThrow() }, setOf("$OWN.paper"))
    // The person chose an icon that this release retires.
    val retired = start {
        packageManager.setComponentEnabledSetting(ComponentName("$OWN.linen"), 1, 1)
        packageManager.setComponentEnabledSetting(ComponentName(OWN), 2, 1)
        same(read(this).icon, null)
    }
    same(retired, setOf(OWN))
}
