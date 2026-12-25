package exact.android

import android.content.Context
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import exact.android.app.RustModule
import java.io.File
import java.nio.ByteBuffer
import java.util.concurrent.CompletableFuture
import java.util.concurrent.ExecutionException
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicReference
import kotlin.coroutines.*

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Unit>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private class Call(val lease: ExactModuleContext, private val answer: CompletableFuture<ByteArray>) {
    fun bytes(): ByteArray = answer.get(20, TimeUnit.SECONDS)
    fun number() = Arguments(bytes()).run { number().also { end() } }
    fun declined() = runCatching { bytes() }.exceptionOrNull() is ExecutionException
}

/** One session of the app. The host gives each call a lease of its own. */
private class Session(name: String) {
    private val files = File(name).absoluteFile
    private val folder = File(files, "modules/my-notes")
    private val calls = GeneratedLocalCalls()
    private val context = ExactModuleContext(androidContext = Context(files))
    private val leases = mutableListOf<ExactModuleContext>()

    fun call(
        operation: String,
        module: String = "my-notes",
        arguments: Answer.() -> Unit = { list(emptyList<Unit>(), 0) {} },
    ): Call {
        val lease = ExactModuleContext(androidContext = Context(files), session = context).also(leases::add)
        val answer = CompletableFuture<ByteArray>()
        val bytes = Answer().apply(arguments).finish()
        val invoke = suspend {
            calls.invoke(lease, "local/$module", operation, bytes) { _, _, _, _ -> error("view") }
        }
        invoke.startCoroutine(Continuation(EmptyCoroutineContext) {
            it.fold(answer::complete, answer::completeExceptionally)
        })
        return Call(lease, answer)
    }

    fun fail(how: String) = call("fail") { list(listOf(how), 1) { record(1) { text(it) } } }

    /** The host closes the session's services before its calls. */
    fun close(between: () -> Unit = {}) {
        context.close()
        between()
        leases.forEach { it.close() }
    }

    /** Return when the provider has begun a call that ends only if it is cancelled. */
    fun waits() {
        repeat(2_000) { if (File(folder, "waits").exists()) return else Thread.sleep(10) }
        error("the provider did not start")
    }

    /** The calls that the provider had counted when the closed session dropped it. */
    fun counted(): String {
        Thread.getAllStackTraces().keys.filter { it.name == "my-notes" }.forEach { it.join(20_000) }
        return File(folder, "closed").readText()
    }
}

/** A value of each kind goes to Rust and comes back. */
private fun Session.keep() {
    val note = Arguments(call("keep") {
        list(listOf("Heron \"é😀\""), 1) { title ->
            record(3) {
                boolean(true)
                number(5.0)
                text(title)
            }
        }
    }.bytes())
    note.record(5) {
        check(note.option { note.text() } == null && !note.boolean() && note.number() == 2.5)
        check(note.list(9) { note.text() } == listOf("bird", "é😀") && note.text() == "Heron \"é😀\"")
    }
    note.end()
}

private fun aProviderKeepsItsStateForOneSession() {
    val one = Session("one")
    val other = Session("other")
    one.keep()
    other.keep()
    check((1..3).map { one.call("count") }.map { it.number() } == listOf(1.0, 2.0, 3.0))
    check(other.call("count").number() == 1.0)
    check(one.call("now", module = "clock").number() == 21.0)

    check(one.fail("refuse").declined() && one.fail("infinite").declined())
    check(one.call("count") { list(listOf(1.0), 1) { number(it) } }.declined()) { "count takes no argument" }
    check(one.call("count").number() == 4.0) { "a refusal ended the provider" }
    one.close()
    other.close()
    check(one.counted() == "4" && other.counted() == "1")
}

private fun aCancelledCallLeavesTheThreadToTheNext() {
    val session = Session("busy")
    // The first call starts the thread, so all the calls after it wait.
    val running = session.call("wait")
    session.waits()
    val waiting = (1..31).map { session.call("count") }
    check(session.call("count").declined()) { "more calls wait than the queue holds" }
    running.lease.close()
    check(running.bytes().contentEquals(byteArrayOf(3)))
    check(waiting.map { it.number() } == (1..31).map { it.toDouble() })

    val last = session.call("wait")
    val behind = session.call("count")
    session.close {
        last.lease.close()
        check(behind.declined()) { "a waiting call ran after its session closed" }
    }
    check(session.counted() == "31") { "the provider outlived its session" }
    check(session.call("count").declined()) { "a closed session answered" }
}

private fun aPanicEndsTheProvider() {
    val session = Session("panic")
    session.keep()
    check(session.call("count").number() == 1.0)
    check(session.fail("panic").declined() && session.call("count").declined())
    session.close()
    check(session.counted() == "1")
}

private class Freed : RustModule("my-notes") {
    val on = AtomicReference<Thread>()
    override fun open(folder: ByteArray) = 1L
    override fun invoke(provider: Long, operation: ByteArray, arguments: ByteArray, cancelled: ByteBuffer) = byteArrayOf()
    override fun cancel(cancelled: ByteBuffer) = Unit
    override fun free(provider: Long) = check(on.compareAndSet(null, Thread.currentThread()))
}

/** The idle thread ends at the same time as `close` returns, so try both orders. */
private fun theThreadOfTheCallsFreesTheProvider() = repeat(500) {
    val module = Freed()
    val answer = CompletableFuture<Thread>()
    val lease = ExactModuleContext(androidContext = Context(File("freed")))
    suspend { module.call(lease, "any", byteArrayOf()) }.startCoroutine(Continuation(EmptyCoroutineContext) {
        answer.complete(Thread.currentThread())
    })
    val calls = answer.get(20, TimeUnit.SECONDS)
    module.close()
    calls.join(20_000)
    check(module.on.get() === calls) { "${module.on.get()} freed the provider" }
}

fun main() {
    // A failed check must also end the program while a provider's thread runs.
    Thread.setDefaultUncaughtExceptionHandler { _, failure ->
        failure.printStackTrace()
        Runtime.getRuntime().halt(1)
    }
    aProviderKeepsItsStateForOneSession()
    aCancelledCallLeavesTheThreadToTheNext()
    aPanicEndsTheProvider()
    theThreadOfTheCallsFreesTheProvider()
}
