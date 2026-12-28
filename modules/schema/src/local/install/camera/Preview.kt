package exact.local.camera

internal interface Lens {
    fun start(result: (Boolean) -> Unit)
    fun close(completion: () -> Unit)
}

/** The UI thread owns the selected lens, the review and pending restarts. */
internal class Preview(
    private val open: (Boolean) -> Lens?,
    private val phase: (String) -> Unit,
    private val unavailable: () -> Unit,
) {
    private enum class State { CLOSED, STARTING, LIVE, TAKING, HELD }
    private var state = State.CLOSED
    private var front: Boolean? = null
    private var camera: Lens? = null
    private var visible = false
    private var closing = false
    private var restart = false

    fun select(facing: Boolean) {
        if (front == facing) return
        front = facing
        if (state == State.HELD || state == State.TAKING) return
        stop()
        resume()
    }

    fun show(value: Boolean) {
        visible = value
        if (visible) resume() else stop()
    }

    private fun resume() {
        val facing = front ?: return
        if (!visible || state != State.CLOSED) return
        // Camera2 can keep the texture until the previous device closes.
        if (closing) {
            restart = true
            return
        }
        val current = open(facing) ?: return unavailable()
        camera = current
        state = State.STARTING
        phase("starting")
        current.start { ok ->
            if (camera !== current) return@start
            if (!ok) {
                stop()
                unavailable()
            } else if (state == State.STARTING) {
                state = State.LIVE
                phase("live")
            }
        }
    }

    private fun stop() {
        restart = false
        if (state != State.HELD) state = State.CLOSED
        val previous = camera ?: return
        camera = null
        closing = true
        previous.close {
            closing = false
            if (restart) resume()
        }
    }

    fun shutter(copy: () -> Boolean) {
        if (state != State.LIVE) return
        state = State.TAKING
        val copied = copy()
        if (copied) state = State.HELD
        stop()
        if (copied) phase("review") else unavailable()
    }

    fun retake(clear: () -> Unit) {
        if (state != State.HELD) return
        clear()
        state = State.CLOSED
        resume()
    }

    fun destroy() {
        front = null
        stop()
    }
}

// The worker may receive a terminal device error before onOpened or
// after close was requested. Neither path needs a further onClosed.
internal class DeviceClose {
    private var pending = false
    private var completion: (() -> Unit)? = null

    fun opening() { pending = true }

    fun ended() {
        pending = false
        val done = completion
        completion = null
        done?.invoke()
    }

    fun await(done: () -> Unit) {
        if (pending) completion = done else done()
    }
}
