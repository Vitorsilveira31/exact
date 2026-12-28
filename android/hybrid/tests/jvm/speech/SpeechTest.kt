package exact.local.speech_synthesis

import android.content.Context
import android.os.Handler
import android.provider.Settings
import android.speech.tts.TextToSpeech
import exact.android.ExactModuleContext
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine

data class SpeechSynthesisState(val charIndex: Double, val charLength: Double, val utterance: String, val paused: Boolean)
data class SpeechSynthesisEnd(val error: String?, val utterance: String)
data class SpeechSynthesisVoice(val voiceURI: String, val name: String, val lang: String,
    val quality: String, val localService: Boolean, val default: Boolean)
data class SpeechUtteranceInfo(val id: String)

fun main() {
    val session = ExactModuleContext()
    fun call() = ExactModuleContext(androidContext = Context(), session = session)
    val marks = mutableListOf<SpeechSynthesisState>()
    val replies = mutableListOf<Result<SpeechUtteranceInfo>>()
    fun readTea(lease: ExactModuleContext = call(), lang: String = "ja-JP", rate: Double? = null, queue: Boolean? = null) {
        val request = suspend { speak(lease, "🍵を飲む", lang, rate, queue) }
        request.startCoroutine(Continuation(EmptyCoroutineContext) { replies.add(it) })
        Handler.drain()
    }
    fun expect(id: String = "", start: Int = 0, length: Int = 0) {
        Handler.drain()
        check(marks.last() == SpeechSynthesisState(start.toDouble(), length.toDouble(), id, false))
    }
    var ended = false
    val stream = call()
    val read = suspend { speechSynthesisState(stream) { marks.add(it) } }
    read.startCoroutine(Continuation(EmptyCoroutineContext) { it.getOrThrow(); ended = true })
    expect()

    val retired = call()
    readTea(retired)
    val late = TextToSpeech.current
    late.ready(0)
    retired.close()
    Handler.drain()
    check(late.closed && replies.single().isFailure) { "retired lookup still active" }
    val queued = call()
    readTea(queued)
    val ready = TextToSpeech.current
    ready.ready(0)
    kotlin.concurrent.thread { queued.retire() }.join()
    expect()
    check(ready.id.isEmpty() && ready.closed && replies.last().isFailure)
    readTea()
    val replaced = TextToSpeech.current
    readTea()
    val voice = TextToSpeech.current
    check(replaced.closed && replies.last().isFailure)
    readTea(queue = true)
    replaced.ready(0)
    voice.ready(0)
    Handler.drain()
    val first = replies[replies.lastIndex - 1].getOrThrow().id
    check(voice.mode == TextToSpeech.QUEUE_ADD && voice.id == replies.last().getOrThrow().id)
    val events = voice.listener
    expect()
    events.onStart(first)
    events.onRangeStart(first, 2, 3, 0)
    events.onRangeStart(first, 0, 1, 0)
    events.onRangeStart(first, 1, 3, 0)
    events.onRangeStart(first, 4, 6, 0)
    expect(first, 2, 1)
    readTea()
    val next = replies.last().getOrThrow().id
    check(next != first && voice.mode == TextToSpeech.QUEUE_FLUSH)
    events.onStart(next)
    events.onRangeStart(next, 4, 5, 0)
    events.onRangeStart(first, 0, 2, 0)
    events.onDone(first)
    events.onError(first)
    expect(next, 4, 1)
    events.onDone(next)
    events.onRangeStart(next, 2, 3, 0)
    expect()
    readTea()
    val failed = replies.last().getOrThrow().id
    events.onStart(failed)
    events.onRangeStart(failed, 2, 3, 0)
    expect(failed, 2, 1)
    events.onError(failed)
    events.onRangeStart(failed, 2, 3, 0)
    expect()
    readTea()
    val previous = voice.id
    readTea(lang = "und")
    check(replies.last().isFailure && voice.id == previous)
    expect()
    readTea()
    val stop = suspend { cancelSpeech(call()) }
    stop.startCoroutine(Continuation(EmptyCoroutineContext) { it.getOrThrow() })
    events.onRangeStart(voice.id, 2, 3, 0)
    expect()

    fun ask(id: String): () -> Result<SpeechSynthesisEnd>? {
        var answer: Result<SpeechSynthesisEnd>? = null
        val request = suspend { speechSynthesisEnd(call(), id) }
        request.startCoroutine(Continuation(EmptyCoroutineContext) {
            check(answer == null) { "answered twice" }
            answer = it
        })
        Handler.drain()
        return { Handler.drain(); answer }
    }
    fun say(rate: Double? = null): String { readTea(rate = rate); return replies.last().getOrThrow().id }
    fun expect(answer: () -> Result<SpeechSynthesisEnd>?, id: String, error: String?) =
        check(answer()?.getOrThrow() == SpeechSynthesisEnd(error, id)) { "${answer()}, not $error" }

    expect(ask(first), first, "interrupted")
    expect(ask(next), next, null)
    expect(ask(failed), failed, "synthesis-failed")
    val a = say()
    events.onStart(a)
    expect(a)
    val controls = suspend {
        check(!pauseSpeech(call(), a) && !resumeSpeech(call(), a))
        enqueueSpeech(call(), "B", "ja-JP")
    }
    controls.startCoroutine(Continuation(EmptyCoroutineContext) { replies.add(it) })
    Handler.drain()
    val b = replies.last().getOrThrow().id
    check(voice.mode == TextToSpeech.QUEUE_ADD)
    expect(a)
    val aEnd = ask(a)
    val bEnd = ask(b)
    events.onDone(a)
    expect(aEnd, a, null)
    expect(a)
    events.onStart(b)
    expect(b)
    readTea(queue = true)
    val c = voice.id
    stop.startCoroutine(Continuation(EmptyCoroutineContext) { it.getOrThrow() })
    events.onStart(c)
    expect()
    expect(bEnd, b, "interrupted")
    expect(ask(c), c, "canceled")
    val slow = say(0.6)
    check(voice.rate == 0.9f) { "slow ${voice.rate}" }
    events.onStart(slow)
    val replacedEnd = ask(slow)
    check(replacedEnd() == null) { "answered before the end" }
    readTea(queue = true)
    val queuedId = voice.id
    val whole = say()
    expect(ask(queuedId), queuedId, "canceled")
    check(voice.rate == 1.5f) { "normal ${voice.rate}" }
    expect(replacedEnd, slow, "interrupted")
    val both = listOf(ask(whole), ask(whole))
    events.onStop(slow, true)
    events.onStart(whole)
    events.onDone(whole)
    events.onError(whole, TextToSpeech.ERROR_NETWORK)
    both.forEach { expect(it, whole, null) }
    val codes = mapOf(TextToSpeech.ERROR_NETWORK to "network", TextToSpeech.ERROR_NETWORK_TIMEOUT to "network",
        TextToSpeech.ERROR_NOT_INSTALLED_YET to "voice-unavailable", TextToSpeech.ERROR to "synthesis-failed")
    for ((code, name) in codes) say().let { events.onError(it, code); expect(ask(it), it, name) }
    for ((interrupted, name) in mapOf(true to "interrupted", false to "canceled"))
        say().let { events.onStop(it, interrupted); expect(ask(it), it, name) }
    Settings.Secure.chosen = 5
    say(0.1)
    check(voice.rate == 0.1f) { "slowest ${voice.rate}" }
    Settings.Secure.chosen = 150
    val spoken = voice.id
    for (rate in listOf(0.0, 0.09, 10.1, Double.NaN)) readTea(rate = rate).also { check(replies.last().isFailure) }
    check(voice.id == spoken) { "spoke at a refused rate" }
    events.onStart(spoken)
    expect(spoken)
    val selected = suspend { speak(call(), "茶", "ja-JP", null, false, "tea") }
    voice.voices = emptySet()
    selected.startCoroutine(Continuation(EmptyCoroutineContext) { replies.add(it) })
    Handler.drain()
    check((replies.last().exceptionOrNull() as exact.android.ExactCallFailure).code == "invalidArgument")
    check(voice.id == spoken)
    expect(spoken)
    readTea(lang = "und")
    check(replies.last().isFailure)
    expect(spoken)
    voice.voices = setOf(voice.defaultVoice)
    selected.startCoroutine(Continuation(EmptyCoroutineContext) { replies.add(it) })
    Handler.drain()
    check(voice.selected === voice.defaultVoice && replies.last().isSuccess)
    val last = say()
    repeat(32) { say() }
    expect(ask(last), last, "canceled")
    val open = say()
    check(ask(last)()!!.isFailure) { "kept every utterance" }
    val openEnd = ask(open)
    val activity = android.app.Activity()
    val watch = ExactModuleContext(androidContext = activity, session = session)
    val lists = mutableListOf<List<SpeechSynthesisVoice>>()
    val observe = suspend { speechSynthesisVoices(watch) { lists.add(it) } }
    observe.startCoroutine(Continuation(EmptyCoroutineContext) { it.getOrThrow() })
    Handler.drain()
    check(lists.single().isEmpty())
    TextToSpeech.current.ready(0)
    Handler.drain()
    check(lists.last().single().voiceURI == "tea")
    activity.observer!!.onActivityResumed(activity)
    Handler.drain()
    TextToSpeech.current.voices = emptySet()
    TextToSpeech.current.ready(0)
    Handler.drain()
    check(lists.last().isEmpty())
    watch.close()
    Handler.drain()
    check(activity.observer == null)
    fun reload(fail: Boolean, readyBeforeStop: Boolean = false) {
        val lease = ExactModuleContext(androidContext = activity, session = session)
        val samples = mutableListOf<List<SpeechSynthesisVoice>>()
        var result: Result<List<SpeechSynthesisVoice>>? = null
        suspend { speechSynthesisVoices(lease) { samples.add(it) } }
            .startCoroutine(Continuation(EmptyCoroutineContext) { result = it })
        Handler.drain()
        TextToSpeech.current.ready(0)
        Handler.drain()
        val last = samples.last()
        check(last.single().voiceURI == "tea")
        val observer = activity.observer!!
        observer.onActivityResumed(activity)
        Handler.drain()
        val loading = TextToSpeech.current
        if (readyBeforeStop) {
            loading.voices = emptySet()
            loading.ready(0)
        }
        if (fail) loading.ready(TextToSpeech.ERROR) else lease.close()
        Handler.drain()
        check(activity.observer == null && loading.closed)
        lease.close()
        observer.onActivityResumed(activity)
        loading.ready(0)
        Handler.drain()
        val expected = if (fail) result!!.isFailure else result!!.getOrThrow() == last
        check(expected && samples.size == 2)
    }
    reload(fail = false)
    reload(fail = false, readyBeforeStop = true)
    reload(fail = true)
    val closer = Thread { session.close() }
    closer.start()
    closer.join()
    Handler.drain()
    check(voice.closed) { "engine survived session close" }
    check(ended) { "stream survived session close" }
    expect(openEnd, open, "canceled")
    stream.close()
    Handler.drain()
    println("SpeechTest passed")
}
