package exact.android

/** The parts of the host that `liveUpdateHost` names. */
internal class ExactActivity : android.app.Activity()

internal class OwnerGate {
    fun post(block: Runnable): Boolean { block.run(); return true }
}
