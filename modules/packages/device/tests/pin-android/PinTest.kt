package exact.android

import android.app.Activity
import android.app.PendingIntent
import android.content.Intent
import android.os.Build
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import kotlin.coroutines.*

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/device"
private const val PIN = "requestPinWidget"

private class Offer(val android: Activity = Activity(), private val choices: List<Pair<String, String>>? = null) {
    private var timer: Runnable? = null
    val context = ExactModuleContext(
        androidContext = android,
        postDelayedHook = { ms, task -> check(ms in 1..2000 && timer == null); timer = task },
        removeCallbacksHook = { if (timer === it) timer = null },
    )
    val counts get() = timer != null
    fun timeOut() = checkNotNull(timer).also { timer = null }.run()
    private var reply: Result<ByteArray>? = null
    val home get() = android.home
    val waits get() = reply == null
    val listens get() = android.application.callbacks.isNotEmpty() || android.receivers.isNotEmpty()

    /** The answer, or the code of the failure. */
    val answer get() = checkNotNull(reply) { "no answer" }.fold(
        { Arguments(it).run { boolean().also { end() } } },
        { (it as? ExactCallFailure)?.code ?: it.message },
    )

    fun ask() = apply {
        val arguments = Answer().run {
            list(listOf(Unit), 1) {
                record(2) {
                    option(choices) { all ->
                        list(all, 16) { (name, value) -> record(2) { text(name); text(value) } }
                    }
                    text("forecast")
                }
            }
            finish()
        }
        val invoke = suspend { GeneratedLocalCalls().invoke(context, ID, PIN, arguments) { _, _, _, _ -> error("view") } }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) {
            check(reply == null) { "a second answer" }
            reply = it
        })
    }
}

/** The widget's receiver has stored the choices. */
private fun Activity.stored() = sendBroadcast(Intent("exact.android.WIDGET_CHOSEN").setPackage(packageName))

/** The app can be in front again before or after the launcher reports the widget. */
private fun reports() {
    for (stored in listOf<(Offer) -> Unit>(
        { it.android.stored() },
        // A widget without choices has no receiver that stores them, and the launcher tells the app itself.
        { checkNotNull(checkNotNull(it.home.offered).second).send() },
    )) {
        val late = Offer().ask()
        late.android.pause()
        late.android.resume()
        check(late.waits && late.counts)
        // The report of another widget is no answer.
        stored(late)
        check(late.waits)
        late.home.widgets = intArrayOf(4, 7)
        stored(late)
        check(late.answer == true && !late.listens && !late.counts)

        val early = Offer().ask()
        early.android.pause()
        early.home.widgets = intArrayOf(4, 7)
        stored(early)
        check(early.answer == true && !early.listens)
        early.android.resume()
    }

    // A launcher that never reports has added the widget all the same.
    val silent = Offer().ask()
    silent.android.pause()
    silent.android.resume()
    silent.home.widgets = intArrayOf(4, 7)
    silent.timeOut()
    check(silent.answer == true && !silent.listens)

    // The time runs only while the app is in front.
    val covered = Offer().ask()
    repeat(2) {
        covered.android.pause()
        check(!covered.counts)
        covered.android.resume()
        check(covered.counts && covered.waits)
    }
}

/** Android can make the activity again below the offer. The call ends with the old one, whose session is gone. */
private fun madeAgain() {
    for (returned in listOf(false, true)) {
        val old = Offer().ask()
        old.android.pause()
        if (returned) old.android.resume()
        old.context.close()
        check(!old.listens && !old.counts)
        old.home.widgets = intArrayOf(4, 7)
        old.android.stored()
        old.android.resume()
        check(old.waits)
    }
}

/** The launcher's late answer to one offer has the choices of that offer. */
private fun nextOffer() {
    val activity = Activity()
    fun offer(city: String): PendingIntent {
        val offer = Offer(activity, listOf("city" to city)).ask()
        val added = checkNotNull(checkNotNull(offer.home.offered).second)
        activity.pause()
        activity.resume()
        offer.timeOut()
        check(offer.answer == "Cancelled")
        return added
    }
    val oslo = offer("oslo")
    val rome = offer("rome")
    check(listOf(oslo, rome).map { it.intent.extras["choices"] } == listOf("city\u0000oslo", "city\u0000rome"))
}

fun main() {
    reports()
    madeAgain()
    nextOffer()
    // A NUL separates the stored choices, so one inside a choice would move the others.
    for (choice in listOf("ci\u0000ty" to "oslo", "city" to "os\u0000lo")) {
        val refused = Offer(choices = listOf(choice, "unit" to "c")).ask()
        check(refused.answer == "InvalidArgument" && refused.home.offered == null && !refused.listens)
    }

    // The host runs it only for a press, one at a time.
    check(GeneratedLocalCalls().presentation(ID, PIN) == emptySet<String>())

    // The person adds the widget, and its receiver gets the choice.
    val oslo = Offer(choices = listOf("city" to "oslo", "unit" to "c")).ask()
    val (widget, added) = checkNotNull(oslo.home.offered)
    check(widget.name == "exact.android.ExactWidget_666f726563617374")
    val store = checkNotNull(added).intent
    check(store.component == widget && store.action == "exact.android.WIDGET_ADDED")
    check(store.extras == mapOf("choices" to "city\u0000oslo\u0000unit\u0000c"))
    // The app is still in front until the launcher shows its offer.
    oslo.android.resume()
    check(oslo.waits)
    oslo.android.pause()
    oslo.home.widgets = intArrayOf(4, 7)
    check(oslo.waits)
    oslo.android.resume()
    check(oslo.answer == true && !oslo.listens)

    // The person closes the offer. A widget that goes meanwhile is no new one.
    val closed = Offer().ask()
    closed.android.pause()
    closed.home.widgets = intArrayOf()
    closed.android.resume()
    check(closed.waits)
    closed.timeOut()
    check(closed.answer == "Cancelled" && !closed.listens)

    // A launcher that cannot add a widget, one that refuses this one, and Android 11.
    for (cannot in listOf<(Activity) -> Unit>(
        { it.home.isRequestPinAppWidgetSupported = false }, { it.home.takes = false }, { Build.VERSION.SDK_INT = 30 },
    )) {
        val refused = Offer(Activity().also(cannot)).ask()
        check(refused.answer == false && refused.home.offered == null && !refused.listens)
    }
    Build.VERSION.SDK_INT = 31

    // The call ends with its session, and answers no more.
    val gone = Offer().ask()
    gone.context.retire()
    check(!gone.listens && gone.waits)
}
