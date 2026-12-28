package exact.android

import android.app.Activity
import android.content.ClipData
import android.content.ClipData.Item
import android.net.Uri
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import java.util.concurrent.CompletableFuture
import java.util.concurrent.TimeUnit
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/clipboard"
private const val LIMIT = 1 shl 20

private fun read(clip: ClipData?, ends: Boolean = false): Result<String?> {
    val activity = Activity().also { it.clipboard.clip = clip }
    val context = ExactModuleContext(androidContext = activity, postMainHook = { it() })
    if (ends) activity.onService = { context.retire() }
    val answer = CompletableFuture<Result<ByteArray>>()
    val invoke = suspend {
        // A call without arguments sends an empty record.
        GeneratedLocalCalls().invoke(context, ID, "readText", byteArrayOf(6, 0, 0, 0, 0)) { _, _, _, _ -> error("view") }
    }
    invoke.startCoroutine(Continuation(EmptyCoroutineContext) { answer.complete(it) })
    val reply = answer.get(10, TimeUnit.SECONDS)
    val expected = if (ends) 0 else 1
    check(activity.clipboard.reads == expected) { "read ${activity.clipboard.reads} times" }
    return reply.map { bytes ->
        val value = Arguments(bytes)
        value.record(1) { value.option { value.text() } }.also { value.end() }
    }
}

private fun holds(expected: String?, vararg items: Item) {
    val found = read(ClipData(*items)).getOrThrow()
    check(found == expected) { "expected $expected, got $found" }
}

fun main() {
    check(GeneratedLocalCalls().presentation(ID, "readText") != null) { "a read needs a press" }

    check(read(null).getOrThrow() == null) { "an empty clipboard has text" }
    holds(null)
    holds(null, Item(text = ""))
    holds("second", Item(text = ""), Item(text = "second"))
    holds("npm run build\n", Item(text = StringBuilder("npm run build\n")))
    holds("caption", Item(uri = Uri("content://photos/1")), Item(text = "caption"))
    holds("https://example.org", Item(uri = Uri("https://example.org")))
    for (file in listOf("content://photos/1", "CONTENT://photos/1", "File:///sdcard/a", "android.resource://a/1")) {
        holds(null, Item(uri = Uri(file)))
    }

    holds("é".repeat(LIMIT / 2), Item(text = "é".repeat(LIMIT / 2)))
    for (large in listOf("a".repeat(LIMIT + 1), "é".repeat(LIMIT / 2 + 1))) {
        val error = read(ClipData(Item(text = large))).exceptionOrNull()
        check(error?.message == "The clipboard holds more than 1 MiB of text") { "got $error" }
    }

    check(read(ClipData(Item(text = "late")), ends = true).isFailure) { "an ended call read the clipboard" }
}
