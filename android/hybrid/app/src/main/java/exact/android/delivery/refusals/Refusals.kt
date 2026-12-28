package exact.android

import java.lang.ref.WeakReference

/** In `libexact_delivery.so`. */
internal object DeliveryRefusals {
    /** The last refusal as `<reason> <sequence>`. */
    @JvmStatic external fun refused(handle: Long): ByteArray
    @JvmStatic external fun report(handle: Long, reason: String)
}

/** In the library built for the plan. */
internal object RefusalNative {
    /** Gives the refusal to the windows that [app] opens from now on. */
    @JvmStatic external fun set(app: Long, refusal: ByteArray)
    /** Gives the refusal of [app] to an open window. Returns whether the window must be drained. */
    @JvmStatic external fun show(app: Long, session: Long, nowMs: Long): Boolean
}

/** Records [reason] when the host's own [step] fails. */
internal inline fun <T> refusing(session: Long, reason: String, step: () -> T): T =
    refusing(session, reason, { false }, step)

/** As above, unless the failure is [expected]. */
internal inline fun <T> refusing(
    session: Long,
    reason: String,
    expected: (Throwable) -> Boolean,
    step: () -> T,
): T = try {
    step()
} catch (failure: Throwable) {
    if (!expected(failure)) DeliveryRefusals.report(session, reason)
    throw failure
}

/** Tells the windows of the process about the last refused update (LLP 1172.014 E8). */
internal open class RefusedUpdates {
    private val windows = ArrayList<WeakReference<ExactActivity>>()

    fun publishRefusal(session: Long, app: () -> Long) = attempt {
        val handle = app()
        if (session == 0L || handle == 0L) return@attempt
        RefusalNative.set(handle, DeliveryRefusals.refused(session))
        val open = synchronized(windows) { windows.mapNotNull { it.get() } }
        for (window in open) window.owner.post {
            var changed = false
            attempt {
                val shown = window.sessionHandle
                changed = shown != 0L && RefusalNative.show(handle, shown, window.nowMs())
            }
            if (changed) window.drainOwner()
        }
    }

    fun follow(window: ExactActivity) = synchronized(windows) {
        windows.removeAll { it.get()?.isDestroyed != false }
        windows += WeakReference(window)
    }
}

/** Called before the window opens, so that it cannot miss a refusal published meanwhile. */
internal fun ExactActivity.followRefusals() = delivery.follow(this)
