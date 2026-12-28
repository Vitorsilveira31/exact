package exact.android.app

import android.app.Activity
import android.os.Handler
import android.os.TransactionTooLargeException
import exact.android.CommandTargets
import exact.android.ExactCallFailure
import exact.android.ExactCommand
import exact.android.ExactModuleContext
import exact.android.ExactOperationEntry
import exact.android.ExactPermissionDenied
import exact.android.LocalCalls
import exact.android.OwnerGate
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import kotlin.coroutines.resume
import kotlin.coroutines.suspendCoroutine

class GeneratedLocalCalls : ExactOperationEntry {
    override fun presentation(packageId: String, operation: String) = if (operation in listOf("now", "ink.undo", "raw", "sys", "off", "own", "nul")) null else emptySet<String>()

    override suspend fun invoke(
        context: ExactModuleContext,
        packageId: String,
        operation: String,
        arguments: ByteArray,
        command: ExactCommand,
    ): ByteArray {
        if (operation == "now") return ByteArray(4) {
            if (runCatching { emitSample(context, byteArrayOf(1), false) }.isSuccess) 1 else 0
        }
        if (operation == "raw") throw TransactionTooLargeException()
        if (operation == "sys") throw RuntimeException(TransactionTooLargeException())
        if (operation == "off") throw ExactPermissionDenied("Allow notifications in Settings")
        if (operation == "own") throw ExactCallFailure("Unavailable", "The caf\u00e9 is closed")
        if (operation == "nul") throw Exception()
        if (operation == "ink.undo") return byteArrayOf((command("ink", "a", "undo", emptyMap()) as Int).toByte())
        // A prompt over the screen, until the person answers or the call ends.
        return suspendCoroutine { reply ->
            var open = true
            fun close(answer: Byte) {
                if (open) reply.resume(byteArrayOf(answer))
                open = false
            }
            context.onStop { close(0) }
            prompts.add { close(1) }
        }
    }
}

private val prompts = CopyOnWriteArrayList<() -> Unit>()

fun main() {
    samples()
    commands()
    for (answered in listOf(false, true)) presents(answered)
    fails()
}

/** A prompt ends with the screen that asked, even if its answer is already on the way. */
private fun presents(answered: Boolean) {
    prompts.clear()
    val posts = LinkedBlockingQueue<() -> Unit>()
    val replies = mutableListOf<ByteArray?>()
    fun words(vararg values: Long) = ByteBuffer.allocate(values.size * 8)
        .order(ByteOrder.LITTLE_ENDIAN).also { values.forEach(it::putLong) }.array()
    fun frame(bytes: ByteArray) = ByteBuffer.allocate(4 + bytes.size)
        .order(ByteOrder.LITTLE_ENDIAN).putInt(bytes.size).put(bytes).array()
    val text = byteArrayOf(5, 0, 0, 0) + "guard".toByteArray() + byteArrayOf(3, 0, 0, 0) + "ask".toByteArray()
    val frames = ArrayDeque(listOf(frame(words(7, 1) + text), frame(words(-7, 1)), frame(words(8, 2) + text)))
    val calls = object : LocalCalls(Activity()) {
        override fun take(handle: Long): ByteArray? = frames.removeFirstOrNull()
        override fun complete(handle: Long, id: Long, reply: ByteArray?, failure: Int, now: Long) = replies.add(reply)
    }
    fun drain() = calls.drainCalls(5, OwnerGate(posts::offer), { 5L }, { 100L }, false) {}
    fun land() = checkNotNull(posts.poll(20, TimeUnit.SECONDS)) { "no reply" }.invoke()
    fun awaitPrompts(count: Int) {
        val deadline = System.nanoTime() + 20_000_000_000
        while (prompts.size < count) {
            check(System.nanoTime() < deadline) { "no prompt" }
            Handler.drain()
        }
    }
    try {
        calls.resumeCalls()
        drain()
        awaitPrompts(1)
        if (answered) prompts[0]()
        drain()
        land()
        check(replies.single()!!.isEmpty()) { "an answer reached a screen that had gone" }
        drain()
        awaitPrompts(2)
        prompts[1]()
        while (replies.size < 2) land()
        check(replies[1].contentEquals(byteArrayOf(1))) { "the next prompt did not answer" }
    } finally {
        calls.closeCalls()
    }
}

/**
 * The app reads `TooLarge` for a transaction that the module or the system refuses, `PermissionDenied` for a refused
 * permission, and what an `ExactCallFailure` names. Each failure completes its call once, also without a message.
 */
private fun fails() {
    val posts = LinkedBlockingQueue<() -> Unit>()
    val codes = mutableListOf<Int>()
    val replies = mutableListOf<String?>()
    val names = ArrayDeque(listOf("raw", "sys", "off", "own", "nul", "ask"))
    val calls = object : LocalCalls(Activity()) {
        override fun take(handle: Long): ByteArray? = names.removeFirstOrNull()?.let { name ->
            ByteBuffer.allocate(36).order(ByteOrder.LITTLE_ENDIAN)
                .putInt(32).putLong(3L + names.size).putLong(0)
                .putInt(5).put("large".toByteArray()).putInt(3).put(name.toByteArray()).array()
        }

        override fun complete(handle: Long, id: Long, reply: ByteArray?, failure: Int, now: Long): Boolean {
            replies.add(reply?.decodeToString())
            return codes.add(failure)
        }
    }
    try {
        // Without a press, a prompt fails for another reason.
        repeat(6) { count ->
            calls.drainCalls(5, OwnerGate(posts::offer), { 5L }, { 100L }, false) {}
            val deadline = System.nanoTime() + 20_000_000_000
            while (codes.size <= count) {
                check(System.nanoTime() < deadline) { "no reply" }
                Handler.drain()
                posts.poll(10, TimeUnit.MILLISECONDS)?.invoke()
            }
        }
        check(codes == listOf(2, 2, 3, 4, 0, 0)) { "codes $codes" }
        check(replies == listOf(null, null, null, "Unavailable The caf\u00e9 is closed", null, null)) { "replies $replies" }
        for (code in listOf("", "two words", "caf\u00e9", "x".repeat(65))) {
            check(runCatching { ExactCallFailure(code, "") }.isFailure) { "took the code $code" }
        }
    } finally {
        calls.closeCalls()
    }
}

/** The caller of a command gets the answer of its view, or hears that the view has gone. */
private fun commands() {
    val key = "ink" to "a"
    val mounted = Any()
    fun view(token: Any, answer: Any?): CommandTargets = mapOf(key to Pair(token, { _, _ -> answer }))
    val cases = listOf(
        Triple(view(mounted, 0), view(mounted, 3), 3 to 0),
        Triple(emptyMap(), view(mounted, 4), 4 to 0),
        Triple(view(mounted, 0), view(mounted, "three"), null to 0),
        Triple(view(mounted, 0), view(Any(), 5), null to 1),
        Triple(view(mounted, 0), emptyMap(), null to 1),
    )
    for ((before, after, expected) in cases) {
        val posts = LinkedBlockingQueue<() -> Unit>()
        var answer: Pair<Int?, Int>? = null
        val calls = object : LocalCalls(Activity()) {
            private var taken = false
            override fun take(handle: Long): ByteArray? {
                if (taken) return null
                taken = true
                return ByteBuffer.allocate(39).order(ByteOrder.LITTLE_ENDIAN)
                    .putInt(35).putLong(9).putLong(0)
                    .putInt(3).put("ink".toByteArray()).putInt(8).put("ink.undo".toByteArray()).array()
            }
            override fun complete(handle: Long, id: Long, reply: ByteArray?, failure: Int, now: Long): Boolean {
                answer = reply?.single()?.toInt() to failure
                return true
            }
        }
        try {
            calls.publishTargets(before)
            calls.drainCalls(5, OwnerGate(posts::offer), { 5L }, { 100L }, true) {}
            calls.publishTargets(after)
            val deadline = System.nanoTime() + 20_000_000_000
            while (answer == null) {
                check(System.nanoTime() < deadline) { "no answer" }
                Handler.drain()
                posts.poll(5, TimeUnit.MILLISECONDS)?.invoke()
            }
            check(answer == expected) { "$answer instead of $expected" }
        } finally {
            calls.closeCalls()
        }
    }
}

private fun samples() {
    val posts = LinkedBlockingQueue<() -> Unit>()
    val sequences = mutableListOf<Long>()
    val drains = mutableListOf<Int>()
    var answer: ByteArray? = null
    val calls = object : LocalCalls(Activity()) {
        override fun take(handle: Long): ByteArray = ByteBuffer.allocate(36)
            .order(ByteOrder.LITTLE_ENDIAN)
            .putInt(32).putLong(42).putLong(0)
            .putInt(5).put("scale".toByteArray()).putInt(3).put("now".toByteArray()).array()

        override fun sample(handle: Long, id: Long, sequence: Long, bytes: ByteArray, now: Long): Int {
            sequences.add(sequence)
            return when (sequences.size) {
                2 -> 0
                3 -> -1
                else -> 1
            }
        }

        override fun complete(handle: Long, id: Long, reply: ByteArray?, failure: Int, now: Long): Boolean {
            answer = reply
            return true
        }
    }
    try {
        calls.drainCalls(5, OwnerGate(posts::offer), { 5L }, { 100L }, false) {
            if (answer == null) drains.add(sequences.size)
        }
        // Each sample crosses the owner queue before the provider can send the next.
        repeat(5) { checkNotNull(posts.poll(20, TimeUnit.SECONDS)).invoke() }
        check(answer.contentEquals(byteArrayOf(1, 0, 0, 1)))
        check(sequences == listOf(1L, 2L, 2L, 2L)) { "Sample sequences $sequences" }
        check(drains == listOf(1, 3, 4)) { "Drained after attempts $drains" }
    } finally {
        calls.closeCalls()
    }
}
