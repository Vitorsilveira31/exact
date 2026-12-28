package exact.android

import android.content.Context
import android.media.MediaCodec
import android.media.MediaExtractor
import android.media.MediaPlayer
import android.media.Pcm
import android.net.Uri
import android.os.Handler
import exact.android.AudioPlaybackTest.Room
import exact.android.AudioPlaybackTest.Row
import java.util.concurrent.CountDownLatch
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.resume
import kotlin.coroutines.startCoroutine
import kotlin.coroutines.suspendCoroutine
import kotlin.concurrent.thread
import kotlin.math.abs
import kotlin.system.exitProcess

/** Reads the level of sounds whose files have a known loudness. */
internal object PlaybackLevelTest {
    private const val PAUSED = 1
    private const val MUTED = 1 shl 2
    private const val NOTE = "https://example.org/note.mp3"
    private const val WIND = "https://example.org/wind.mp3"
    private const val LIVE = "https://example.org/live.mp3"
    private const val LONG = "https://example.org/long.mp3"
    private const val SLOW = "https://example.org/slow.mp3"
    private const val AGAIN = "https://example.org/again.mp3"
    private const val NEXT = "https://example.org/next.mp3"

    /** A view that reads the level of `id`. */
    private class Reader(room: Room, id: String) {
        val context = ExactModuleContext(androidContext = room)
        val levels = ArrayList<Double>()
        var end: Result<Double>? = null
        private var sent: Continuation<Unit>? = null

        init {
            suspend {
                room.playbackLevel(context, id) {
                    levels += it
                    suspendCoroutine { next -> sent = next }
                }
            }.startCoroutine(
                object : Continuation<Double> {
                    override val context = EmptyCoroutineContext
                    override fun resumeWith(result: Result<Double>) { end = result }
                },
            )
            Handler.settle()
            answer()
        }

        /** The view has got the level. The app says so on a thread of its own. */
        fun answer() {
            val next = sent ?: return
            sent = null
            thread { next.resume(Unit) }.join()
            check(!looking) { "it goes on beside the main thread" }
            Handler.settle()
        }
    }

    /** Whether a reader waits for its next look. */
    private val looking get() = Handler.delayed.any { it.value == 60L }

    private fun look(reader: Reader) {
        val next = Handler.delayed.single { it.value == 60L }
        Handler.delayed.remove(next)
        next.key.run()
        Handler.settle()
        reader.answer()
    }

    private fun MediaPlayer.look(ms: Int, reader: Reader): Double {
        position = ms
        look(reader)
        return reader.levels.last()
    }

    /** A sound starts, which wakes a reader. */
    private fun Room.play(reader: Reader, vararg rows: Row) {
        send(*rows)
        reader.answer()
    }

    /** Whether the player was told last to start. */
    private fun MediaPlayer.runs() = take().split(' ').last { it == "start" || it == "pause" } == "start"

    private fun expect(level: Double, expected: Double, label: String) =
        check(abs(level - expected) < 0.001) { "$label: expected $expected, got $level" }

    private fun until(label: String, done: () -> Boolean) {
        val deadline = System.nanoTime() + 10_000_000_000
        while (!done()) {
            check(System.nanoTime() < deadline) { label }
            Thread.sleep(1)
        }
    }

    /** Lets the decoder reach the end of its file. */
    private fun decoded(files: Int) = until("the decoder does not end") {
        MediaExtractor.made.size == files && MediaExtractor.made.all { it.released }
    }

    @JvmStatic
    fun main(args: Array<String>) = try {
        run()
    } catch (e: Throwable) {
        // A decoder that still reads would keep the test from ending.
        e.printStackTrace()
        exitProcess(1)
    }

    private fun run() {
        // Each 10 ms has a loudness of its own.
        Pcm.files[NOTE] = Pcm(List(200) { (it * 37 % 100) / 100f })
        Pcm.files[WIND] = Pcm(List(100) { 0.25f })
        Pcm.files[LIVE] = Pcm(List(100) { 0.5f }, seconds = null)
        Pcm.files[LONG] = Pcm(List(100) { 0.5f }, seconds = 601.0)
        Pcm.files[SLOW] = Pcm(List(100) { 0.5f }, endless = true)
        followsTheFile()
        waitsAndGoesOn()
        anotherFile()
        startsMeanwhile()
        countsWholePeaks()
        findsTheSound()
        unfinished()
        opening()
        failures()
        println("PlaybackLevelTest passed")
    }

    private fun at(ms: Int) = Pcm.files.getValue(NOTE).peaks[ms / 10].toDouble()

    private fun loudest(ms: Int, rate: Float = 1f) =
        ((ms - 60 * rate).toInt() / 10 + 1..ms / 10).maxOf { Pcm.files.getValue(NOTE).peaks.getOrElse(it) { 0f } }.toDouble()

    private fun followsTheFile() {
        for (floats in listOf(false, true)) {
            MediaCodec.floats = floats
            Pcm.files[NOTE] = Pcm(Pcm.files.getValue(NOTE).peaks, floats)
            for ((volume, rate) in listOf(1f to 1f, 0.5f to 1f, 1f to 2f, 1f to 0.5f)) {
                val room = Room()
                val reader = Reader(room, "note")
                check(reader.levels == listOf(0.0)) { "the first level is ${reader.levels}" }
                val files = MediaExtractor.made.size
                val player = room.open(Row(1, volume = volume, payload = NOTE, id = "note", rate = rate))
                Handler.settle()
                decoded(files + 1)
                for (ms in listOf(5, 63, 131, 400, 402, 789, 995)) {
                    expect(player.look(ms, reader), loudest(ms, rate) * volume, "$ms ms at $rate, floats $floats")
                }
                expect(player.look(1900, reader), loudest(1900, rate) * volume, "1900 ms at $rate, floats $floats")
                expect(player.look(2500, reader), 0.0, "after the file")
                room.send(Row(1, volume = volume, payload = NOTE, id = "note", rate = rate, flags = MUTED))
                expect(player.look(400, reader), 0.0, "muted")
                reader.context.close()
                look(reader)
                check(reader.end?.isSuccess == true && !looking) { "it reads on after its view has gone" }
                room.onDestroy()
            }
        }
        MediaCodec.floats = false
        Pcm.files[NOTE] = Pcm(Pcm.files.getValue(NOTE).peaks)
    }

    private fun waitsAndGoesOn() {
        val room = Room()
        val files = MediaExtractor.made.size
        val player = room.open(Row(1, payload = NOTE, id = "note"))
        val reader = Reader(room, "note")
        decoded(files + 1)
        val levels = reader.levels.size
        for (step in 1..4) player.look(400, reader)
        check(reader.levels.size == levels + 1) { "an equal level is sent again" }
        expect(player.look(400, reader), 0.0, "a player that waits for its file")
        expect(player.look(460, reader), loudest(460), "a player that goes on")

        room.send(Row(1, PAUSED, payload = NOTE, id = "note"))
        expect(player.look(460, reader), 0.0, "a pause")
        check(!looking) { "it looks at a paused sound" }
        val silent = reader.levels.size
        room.play(reader, Row(1, payload = NOTE, id = "note"))
        check(reader.levels.size == silent && looking) { "Play gives the level before the pause" }
        expect(player.look(520, reader), loudest(520), "Play")
        check(MediaExtractor.made.size == files + 1) { "it read the file again after a pause" }

        room.connect()
        room.onStop()
        expect(player.look(550, reader), 0.0, "off screen")
        check(!looking && player.runs()) { "the sound that plays on off screen is looked at" }
        room.onStart()
        Handler.settle()
        reader.answer()
        expect(player.look(600, reader), loudest(600), "back on screen")

        expect(player.look(300, reader), at(300), "a move back")
        for (ms in listOf(450, 1400)) {
            room.seek(ms)
            expect(player.look(ms, reader), at(ms), "a move to $ms")
            expect(player.look(ms + 20, reader), maxOf(at(ms), at(ms + 10), at(ms + 20)), "after a move to $ms")
        }
        expect(player.look(1480, reader), loudest(1480), "after a move")

        player.complete()
        expect(player.look(600, reader), 0.0, "the end")
        reader.context.close()
        Handler.settle()
        check(reader.end?.isSuccess == true) { "a sleeping reader does not end" }
        room.onDestroy()
    }

    private fun findsTheSound() {
        val room = Room()
        val files = MediaExtractor.made.size
        val wind = Row(1, payload = WIND, id = "wind")
        val other = room.open(wind)
        val reader = Reader(room, "note")
        look(reader)
        check(reader.levels == listOf(0.0) && MediaExtractor.made.size == files) { "it reads another sound" }
        val player = room.open(wind, Row(2, PAUSED, payload = NOTE, id = "note"))
        expect(player.look(300, reader), 0.0, "a paused sound beside one that plays")
        room.send(wind, Row(2, payload = NOTE, id = "note"))
        look(reader)
        decoded(files + 1)
        expect(player.look(330, reader), loudest(330), "a second sound")
        room.send(Row(1, payload = WIND, id = "note"), Row(2, payload = NOTE, id = "other"))
        look(reader)
        decoded(files + 2)
        expect(other.look(100, reader), 0.25, "a sound that gets the id")
        reader.context.close()
        look(reader)
        room.onDestroy()
    }

    /** An app can record again into the same file and show it in a new element. */
    private fun anotherFile() {
        val room = Room()
        val files = MediaExtractor.made.size
        Pcm.files[AGAIN] = Pcm(List(100) { 0.25f })
        val first = room.open(Row(1, payload = AGAIN, id = "note"))
        val reader = Reader(room, "note")
        decoded(files + 1)
        expect(first.look(100, reader), 0.25, "the first file")
        Pcm.files[AGAIN] = Pcm(List(100) { if (it == 45) 1f else 0.75f })
        val second = room.open(Row(2, payload = AGAIN, id = "note"))
        expect(second.look(460, reader), 0.0, "a file that is not read yet")
        decoded(files + 2)
        expect(second.look(480, reader), 0.75, "the second file, from where its player started")
        reader.context.close()
        look(reader)
        room.onDestroy()
    }

    private fun startsMeanwhile() {
        val room = Room()
        val context = ExactModuleContext(androidContext = room)
        var sent: Continuation<Unit>? = null
        suspend { room.playbackLevel(context, "note") { suspendCoroutine { next -> sent = next } } }
            .startCoroutine(Continuation(EmptyCoroutineContext) {})
        Handler.settle()
        room.open(Row(1, payload = NOTE, id = "note"))
        Handler.settle()
        thread { sent!!.resume(Unit) }.join()
        Handler.settle()
        check(looking) { "a sound that starts while the view takes a level is not heard" }
        Handler.delayed.clear()
        context.close()
        Handler.settle()
        room.onDestroy()
    }

    private fun countsWholePeaks() {
        // Each packet ends in the middle of 10 ms.
        val half = Pcm(List(100) { 0.5f }, shift = 5_000)
        val held = CountDownLatch(1)
        Pcm.files[NEXT] = half
        MediaCodec.held = held
        val peaks = SoundPeaks { it.setDataSource(Context(), Uri.parse(NEXT), null); true }
        until("nothing is decoded") { MediaCodec.waits }
        expect(peaks.at(0, 0, 1f).toDouble(), 0.5, "a whole peak")
        expect(peaks.at(10, 10, 1f).toDouble(), 0.0, "a peak that can still rise")
        held.countDown()
        MediaCodec.held = null
        until("the last peak is missing") { peaks.at(1000, 1000, 1f) > 0.4f }
    }

    private fun unfinished() {
        val main = Thread.currentThread()
        val room = Room().apply {
            server = {
                check(Thread.currentThread() === main) { "the decoder asks the activity for the address" }
                it.replace("/served/", "/")
            }
        }
        val served = Row(1, payload = SLOW.replace(".org/", ".org/served/"), id = "note")
        val files = MediaExtractor.made.size
        val player = room.open(served)
        val reader = Reader(room, "note")
        while (reader.levels.last() == 0.0) player.look(player.position xor 10, reader)
        check(MediaExtractor.made.count { !it.released } == 1) { "no file is being read" }
        room.send(Row(1, PAUSED, payload = served.payload, id = "note"))
        look(reader)
        room.play(reader, served)
        look(reader)
        check(MediaExtractor.made.size == files + 1 && !MediaExtractor.made.last().released) {
            "a pause ends the read of the file"
        }
        room.send()
        look(reader)
        decoded(files + 1)

        room.open(served)
        Handler.settle()
        until("the element does not come back") { MediaExtractor.made.size == files + 2 }
        room.onDestroy()
        reader.context.close()
        decoded(files + 2)
        Handler.delayed.clear()
        Handler.settle()
    }

    /** An address that takes long to answer keeps neither the activity nor a decoder. */
    private fun opening() {
        val room = Room()
        val files = MediaExtractor.made.size
        val answer = CountDownLatch(1)
        MediaExtractor.answer = answer
        room.open(Row(1, payload = NOTE, id = "note"))
        val reader = Reader(room, "note")
        until("it does not open the file") { MediaExtractor.made.size == files + 1 && MediaExtractor.made.last().context != null }
        check(MediaExtractor.made.last().context === room.applicationContext) { "the open file holds the activity" }
        val decoders = MediaCodec.made
        reader.context.close()
        look(reader)
        answer.countDown()
        decoded(files + 1)
        check(MediaCodec.made == decoders) { "it decodes for a view that has gone" }
        MediaExtractor.answer = null
        room.onDestroy()
    }

    private fun failures() {
        for (source in listOf(LIVE, LONG, "https://example.org/gone.mp3")) {
            val room = Room()
            val files = MediaExtractor.made.size
            val player = room.open(Row(1, payload = source, id = "note"))
            val reader = Reader(room, "note")
            decoded(files + 1)
            // The reader can meet the failure before its first wait.
            if (reader.end == null) look(reader)
            val error = reader.end?.exceptionOrNull() as? ExactCallFailure
            val reason = if (source.endsWith("gone.mp3")) "cannot be read" else "ends within 10 minutes"
            check(error?.code == "Unavailable" && reason in error.reason && !looking) { "$source gives ${reader.end}" }
            check("example.org" !in error.reason) { "the reason names the file" }
            check(player.runs()) { "$source stops" }
            room.onDestroy()
        }
    }
}
