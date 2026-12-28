package exact.android

import android.app.Activity
import android.os.Build
import android.os.TransactionTooLargeException
import exact.android.app.Answer
import exact.android.app.Arguments
import exact.android.app.GeneratedLocalCalls
import exact.modules.exact_clipboard.writeClipboardText
import java.util.concurrent.CompletableFuture
import java.util.concurrent.Executors
import java.util.concurrent.TimeUnit
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

internal typealias CommandTargets = Map<Pair<String, String>, Pair<Any, (String, Map<String, Any?>) -> Any?>>

internal interface OwnerGate {
    fun post(block: Runnable): Boolean
}

private const val ID = "local/@exact/clipboard"
private const val SENSITIVE = "android.content.extra.IS_SENSITIVE"
private const val LIMIT = 1_000_000

private val worker = Executors.newSingleThreadExecutor { Thread(it).apply { isDaemon = true } }
private val activity = Activity()
private val clip get() = activity.clipboard.clip!!

private fun call(name: String, arguments: Answer, before: (ExactModuleContext) -> Unit = {}): Result<ByteArray> {
    val context = ExactModuleContext(androidContext = activity, postMainHook = { it() }).also(before)
    val answer = CompletableFuture<Result<ByteArray>>()
    val invoke = suspend {
        GeneratedLocalCalls().invoke(context, ID, name, arguments.finish()) { _, _, _, _ -> error("view") }
    }
    worker.execute { invoke.startCoroutine(Continuation(EmptyCoroutineContext) { answer.complete(it) }) }
    return answer.get(10, TimeUnit.SECONDS)
}

/** The one argument of a call: a record whose fields follow each other by name. */
private fun record(fields: Int, write: Answer.() -> Unit) = Answer().apply {
    list(listOf(Unit), 1) { record(fields) { write() } }
}

private fun html(
    html: String, text: String? = null, sensitive: Boolean? = null, before: (ExactModuleContext) -> Unit = {},
) = call("writeHtml", record(5) {
    option(null, ::number)
    text(html)
    option(null, ::boolean)
    option(sensitive, ::boolean)
    option(text, ::text)
}, before).map { bytes -> Arguments(bytes).run { text().also { end() } } }

private fun text(text: String, sensitive: Boolean? = null) = call("writeText", record(4) {
    option(null, ::number)
    option(null, ::boolean)
    option(sensitive, ::boolean)
    text(text)
})

private fun hidden() = clip.description.extras?.values?.get(SENSITIVE) == true

fun main() {
    System.loadLibrary("exact_pkg_clipboard")

    val dirty = "<b onclick=\"steal()\">Total</b> 42<script>alert(1)</script>"
    check(html(dirty, text = "Total 42").getOrThrow() == "<b>Total</b> 42")
    clip.getItemAt(0).run {
        check(htmlText == "<b>Total</b> 42") { "the clipboard has $htmlText" }
        check(text == "Total 42") { "plain text is $text" }
    }
    check(!hidden()) { "every write is a secret" }

    html(dirty).getOrThrow()
    check(clip.getItemAt(0).text == "Total 42") { "plain text is ${clip.getItemAt(0).text}" }
    val link = "<a href=\"https://example.org/invoice\">Invoice</a>"
    html(link, text = "Open invoice", sensitive = true).getOrThrow()
    check(clip.getItemAt(0).run { htmlText == link && text == "Open invoice" })
    check(hidden()) { "the preview shows the HTML" }

    text("314159", sensitive = true).getOrThrow()
    check(hidden() && clip.getItemAt(0).run { text == "314159" && htmlText == null }) { "the preview shows the text" }
    text("open", sensitive = false).getOrThrow()
    check(!hidden()) { "`sensitive=false` hid the text" }

    // The text and the HTML share one transaction, whose strings are twice as large on Android 10.
    for ((api, fits) in listOf(36 to LIMIT, 29 to LIMIT / 2)) {
        Build.VERSION.SDK_INT = api
        text("a".repeat(fits)).getOrThrow()
        text("😀".repeat(LIMIT / 4)).getOrThrow()
        text("kept").getOrThrow()
        val refused = listOf(
            text("a".repeat(fits + 1)),
            text("é".repeat(LIMIT / 2 + 1)),
            text("😀".repeat(LIMIT / 4 + 1)),
            text("\u0000".repeat(1 shl 19)),
            html("a".repeat(fits / 2 + 1)),
            html("<b>a</b>", text = "a".repeat(fits)),
            // The sanitizer has a limit of its own.
            html("a".repeat((64 shl 20) + 1)),
        )
        for (answer in refused) {
            check(answer.exceptionOrNull() is TransactionTooLargeException) { "Android $api: $answer" }
        }
        check(!writeClipboardText(activity.clipboard, "a".repeat(1 shl 20)))
        check(clip.getItemAt(0).text == "kept") { "a refused write changed the clipboard" }
    }

    check(html("late", before = { it.retire() }).isFailure) { "an ended call wrote" }
    check(html("hidden", before = { it.stopped = true }).isFailure) { "an app in the background wrote" }
    check(clip.getItemAt(0).text == "kept")
}
