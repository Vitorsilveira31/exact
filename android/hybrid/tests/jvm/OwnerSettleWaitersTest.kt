package exact.android

internal fun testOwnerSettleWaiters() {
    fun waiter(target: Long, label: String) = OwnerSettleWaiter(target, followUpAllowed = true) {
        error("The owner ran $label before posting it to the UI")
    }

    val first = waiter(7, "first")
    val second = waiter(7, "second")
    val later = waiter(8, "later")
    val waiters = arrayListOf(first, second, later)
    check(waiters.takeReadyOnDelta(0, 7).isNullOrEmpty())
    check(waiters.takeReadyOnDelta(7, 8).isNullOrEmpty())
    check(waiters.takeReadyOnNoDelta(7, pending = true, inFlight = true).isNullOrEmpty())
    check(waiters.takeReadyOnDelta(8, 9) == listOf(first.action, second.action))

    val current = waiter(9, "current")
    val withheld = waiter(10, "withheld")
    waiters.add(current)
    waiters.add(withheld)
    // Acknowledging the previous flight does not imply that the follow-up
    // could be measured. Even the already-acknowledged waiter must wait.
    repeat(2) { check(waiters.takeReadyOnNoDelta(9, pending = true, inFlight = false).isNullOrEmpty()) }
    check(waiters.takeReadyOnNoDelta(9, pending = true, inFlight = true) == listOf(later.action, current.action))
    check(waiters.takeReadyOnNoDelta(0, pending = false, inFlight = false) == listOf(withheld.action))
    check(waiters.isEmpty())
}

internal fun testWindowScheme() {
    val theme = ExactThemeState()
    theme.startScheme(true)
    val events = mutableListOf<String>()
    var accept = false

    fun drain(whole: Boolean) {
        val scheme = theme.drainScheme(
            accept = {
                events.add("request $it")
                accept
            },
            take = {
                events.add("frame")
                theme.takeScheme(whole)
            },
        )
        decodeScene(scheme, null, { events.add("decode") }, { dark, _, syncingDialogs ->
            check(syncingDialogs)
            events.add("show $dark")
        }) { throw it }
    }

    fun sample(dark: Boolean, palette: Boolean = false) {
        theme.sampleScheme(dark, palette) { next ->
            events.add("post $next")
            if (theme.requestScheme(next) || palette) drain(whole = true)
        }
    }

    sample(true)
    check(events.isEmpty())
    sample(false)
    check(events == listOf("post false", "request false", "frame", "decode"))
    events.clear()

    // A new palette retries the refused scheme and does not stand in for it.
    sample(false, palette = true)
    check(events == listOf("post false", "request false", "frame", "decode"))
    events.clear()

    // The next drain retries before taking a frame. Only a whole frame can carry the change.
    accept = true
    drain(whole = false)
    drain(whole = true)
    check(events == listOf("request false", "frame", "decode", "frame", "decode", "show false"))
    check(theme.takeScheme(true) == null)
    decodeScene(true, IntArray(0), { error("decode") }, { _, _, _ -> error("presented a refused frame") }) {
        check(it.message == "decode")
    }

    // Withdrawing a refused change leaves nothing to retry.
    accept = false
    sample(true)
    check(theme.pending)
    sample(false)
    check(!theme.pending)
}

/** The scene on screen keeps its palette until the scene with the next one is decoded. */
internal fun testPaletteHandover() {
    val theme = ExactThemeState()
    val old = theme.surfaceArgb(false)
    fun palette(surface: Int) = ExactDynamicPalette.baseline().apply { this[ExactDynamicPalette.IDX_SURFACE] = surface }
    val first = palette(0xff246813.toInt())
    val second = palette(0xff135724.toInt())
    fun send(next: IntArray) = theme.queuePalette(checkNotNull(theme.sample(next))) { true }
    fun show(posted: IntArray?) {
        var before = 0
        decodeScene(null, posted, { before = theme.surfaceArgb(false) }, { scheme, next, _ ->
            check(scheme == null)
            theme.present(checkNotNull(next))
        }) { throw it }
        check(posted == null || before != theme.surfaceArgb(false)) { "the palette came before its scene" }
    }

    check(send(first))
    // The delta that was on its way when the palette changed is not whole.
    show(theme.takePalette(false))
    check(theme.surfaceArgb(false) == old)
    val posted = theme.takePalette(true)
    // The system changes again before the UI thread runs the first scene.
    check(send(second))
    check(theme.surfaceArgb(false) == old)
    show(posted)
    check(theme.surfaceArgb(false) == first[ExactDynamicPalette.IDX_SURFACE])
    show(theme.takePalette(true))
    check(theme.surfaceArgb(false) == second[ExactDynamicPalette.IDX_SURFACE])
    check(theme.takePalette(true) == null)

    check(theme.sample(second.copyOf()) == null)
    // The palette on screen is sent again when another one is on its way.
    check(send(first))
    check(send(second))
    check(theme.takePalette(true) === second)
    // A palette that the session refuses gets no scene.
    check(!theme.queuePalette(first) { false })
    check(theme.takePalette(true) == null)
}
