package exact.android

import android.content.ClipboardManager

/** The activity in front of the person, whose main thread runs what was posted when asked. */
internal class ExactActivity {
    val clipboard = ClipboardManager()
    val posted = ArrayDeque<Runnable>()
    val isDestroyed = false
    val isFinishing = false
    var focused = true

    fun hasWindowFocus() = focused
    fun getSystemService(name: String): Any = clipboard.also { check(name == "clipboard") }
    fun postOwnerResult(action: Runnable) = posted.addLast(action)
}

internal class OwnerGate {
    val posted = ArrayDeque<Runnable>()
    fun post(block: Runnable) = posted.add(block)
}

internal object Native {
    var account = 7L
    fun appAuthEpoch(shared: Long) = account.also { check(shared == APP) }
}

/** The Rust queue: one write at a time, each with the next ticket. */
internal object ClipboardNative {
    val waiting = ArrayDeque<String>()
    val finished = mutableListOf<Pair<Long, Int>>()
    var active = 0L
    var issued = 0L

    fun next(handle: Long, lifecycle: Long, account: Long, ticket: LongArray): String? {
        check(handle == SESSION && lifecycle and 1L == 1L && account == Native.account)
        val text = if (active == 0L) waiting.removeFirstOrNull() else null
        if (text != null) active = ++issued
        ticket[0] = active
        return text
    }

    fun finish(handle: Long, ticket: Long, outcome: Int) {
        check(handle == SESSION)
        finished.add(ticket to outcome)
        if (ticket == active) active = 0L
    }
}

private const val SESSION = 1L
private const val APP = 2L

fun main() {
    // The clipboard double refuses a call from a thread named "main". `copyText` is the write that makes one.
    Thread.currentThread().name = "activity"
    val activity = ExactActivity()
    val owner = OwnerGate()
    val writer = ExactClipboardWriter(activity, owner, { SESSION }, { APP })
    writer.setResumed(true)

    /** How each write ended, when `before` happens between its request and its turn on the main thread. */
    fun copy(vararg texts: String, before: () -> Unit = {}): List<Int> {
        ClipboardNative.finished.clear()
        ClipboardNative.waiting.addAll(texts)
        val first = ClipboardNative.issued + 1
        writer.drain()
        before()
        do {
            while (true) (activity.posted.removeFirstOrNull() ?: break).run()
            while (true) (owner.posted.removeFirstOrNull() ?: break).run()
        } while (activity.posted.isNotEmpty())
        val tickets = ClipboardNative.finished.map { it.first }
        check(tickets == texts.indices.map { first + it }) { "answered $tickets" }
        return ClipboardNative.finished.map { it.second }
    }
    fun held() = activity.clipboard.clip?.getItemAt(0)?.text

    check(copy("kept") == listOf(1) && held() == "kept")
    val large = "a".repeat(1_000_001)
    check(copy(large) == listOf(2)) { "a copy that is too large ended as ${ClipboardNative.finished}" }
    check(held() == "kept") { "a refused copy changed the clipboard" }
    check(copy(large, "next") == listOf(2, 1) && held() == "next") { "a refused copy held up the next one" }

    // The session gave up this ticket, so a later drain found none.
    check(copy("stale") { ClipboardNative.active = 0; writer.drain() } == listOf(0))
    check(copy("covered") { activity.focused = false } == listOf(0))
    activity.focused = true
    check(copy("signed out") { Native.account++ } == listOf(0))
    check(copy("left") { writer.setResumed(false); writer.setResumed(true) } == listOf(0))
    check(held() == "next") { "a cancelled copy changed the clipboard" }
    println("ClipboardWriterTest passed")
}
