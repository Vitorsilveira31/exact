package exact.android

import android.content.Context
import android.content.Intent
import android.graphics.ImageDecoder
import android.media.AudioManager
import android.media.MediaPlayer
import android.media.session.MediaSession
import android.os.Handler
import com.sun.net.httpserver.HttpServer
import exact.android.VideoPlaybackTest.Clip
import java.io.IOException
import java.net.InetAddress
import java.net.InetSocketAddress
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.concurrent.CompletableFuture
import java.util.concurrent.CountDownLatch
import kotlin.math.roundToInt

/** Leaves the screen with sounds that share the system controls with each other and with a video. */
internal object AudioPlaybackTest {
    private const val PAUSED = 1
    private const val MUTED = 1 shl 2
    private const val COVERED = 1 shl 6
    private const val TICKS = 1 shl 11
    private const val SONG = "https://example.org/song.mp3"

    class Row(
        val node: Int, val flags: Int = 0, val volume: Float = 1f, val payload: String = SONG,
        val id: String = "", val rate: Float = 1f, val position: Float = -1f,
    )

    class Room(clip: Clip? = null, reports: PlayerReports? = null) : PlaybackLevelActivity() {
        val manager = clip?.manager ?: AudioManager()
        val service = PlaybackService()
        var refuses = false
        var server: (String) -> String = { it }
        private val app = Context()

        override fun getApplicationContext() = app

        override fun startForegroundService(intent: Intent) {
            check(!refuses) { "the app is in the background" }
            super.startForegroundService(intent)
        }

        init {
            services[AudioManager::class.java] = manager
            bindAudio(clip?.host?.stories ?: StoryHost().also { it.reports = reports }) { server(it) }
            onStart()
        }

        fun send(vararg rows: Row) {
            val buf = ByteBuffer.allocate(1024).order(ByteOrder.LITTLE_ENDIAN)
            buf.putInt(0x45584155).putInt(0)
            for (row in rows) {
                buf.putInt(row.node).putInt(1).putInt(row.flags).putFloat(row.volume).putFloat(row.rate)
                if (MEDIA_SEEK) buf.putFloat(row.position)
                buf.putInt(row.payload.length).put(row.payload.toByteArray())
                if (PLAYBACK_LEVEL) buf.putInt(row.id.length).put(row.id.toByteArray())
            }
            buf.putInt(4, buf.position() - 8)
            buf.flip()
            applyAudio(buf)
            Handler.settle()
        }

        /** Runs `fastSeek` for the sound 1, in a scene that changes nothing else. */
        fun seek(ms: Int) {
            val tail = ByteBuffer.allocate(20).order(ByteOrder.LITTLE_ENDIAN)
            tail.putInt(0x4558534B).putInt(1).putInt(1).putInt(ms).putInt(7).flip()
            tail.readSeeks { node, ms -> seekAudio(node, ms) }
            check(tail.remaining() == 4) { "the reader takes its own words" }
        }

        /** Sends the rows and prepares the player of the last one. */
        fun open(vararg rows: Row): MediaPlayer {
            send(*rows)
            return MediaPlayer.latest.also(MediaPlayer::prepare)
        }

        fun connect() = check(service.onStartCommand(serviceIntent, 0, 1) >= 0)

        fun press(label: String) {
            val action = service.notification.action
            check(action.label == label) { "expected $label, got ${action.label}" }
            service.onStartCommand(action.press.intent, 0, 2)
        }
    }

    /** Whether the player started or paused since the last look. */
    private fun MediaPlayer.told(expected: String, label: String) {
        val calls = take().split(' ').filter { it == "start" || it == "pause" }.joinToString(" ")
        check(calls == expected) { "$label: expected <$expected>, got <$calls>" }
    }

    @JvmStatic
    fun main(args: Array<String>) {
        offScreen()
        playAfterTheAppPaused()
        silentOrCovered()
        twoSounds()
        besideAVideo()
        withoutFocus()
        withoutService()
        events()
        fastSeeks()
        boundTime()
        replayAtEnd()
        picture()
        remotePicture()
        println("AudioPlaybackTest passed")
    }

    private fun offScreen() {
        val room = Room()
        val song = room.open(Row(1, payload = "$SONG\u0000Chapter one\u0000Reader\u0000Stories"))
        song.told("start", "Play")
        room.connect()
        check(room.service.notification.title == "Chapter one")
        room.onStop()
        song.told("", "Home paused the sound")
        val earlier = room.manager.focus!!
        room.press("Pause")
        song.told("pause", "notification Pause")
        check(room.manager.focus == null)
        room.press("Play")
        song.told("start", "notification Play")
        earlier.change(-1)
        song.told("", "a late loss of the focus that Pause gave back")
        val updates = room.service.updates
        for (step in 1..5) room.send(Row(1, volume = step / 10f, payload = "$SONG\u0000Chapter two\u0000Reader\u0000"))
        check(MediaPlayer.latest === song) { "a new title opened the sound again" }
        check(room.service.notification.title == "Chapter two")
        check(room.service.updates == updates + 1) { "a new volume sent another notification" }
        room.onStart()
        song.told("", "return")

        room.onStop()
        val next = room.open(Row(1, payload = "https://example.org/next.mp3"))
        check(song.released && room.service.stopped && room.manager.focus == null)
        next.told("", "a new source waits for the screen")
        room.onStart()
        next.told("start", "return with a new source")
        room.onDestroy()
        check(next.released && room.manager.focus == null)
    }

    /** Every handler of an `audio`, whose events follow the rules of a video. */
    private fun events() {
        val heard = Heard { "1 $SONG" }
        val room = Room(reports = heard.reports)
        val song = room.open(Row(1, TICKS))
        heard.strike(song, 250)
        heard.expect("durationchange 60.0, play, timeupdate 0.25", "a sound")
        room.connect()
        room.onStop()
        heard.expect("", "Home, which the sound outlasts")
        room.press("Pause")
        check(!heard.ticking) { "the clock of a paused sound runs" }
        heard.expect("pause", "system Pause")
        room.press("Play")
        heard.expect("play", "system Play")
        room.onStart()
        room.send(Row(1, COVERED or TICKS))
        check(!heard.ticking) { "the clock runs below a page" }
        room.send(Row(1, TICKS))
        heard.expect("", "a page over the sound")
        room.send(Row(1, PAUSED or TICKS))
        heard.expect("pause", "paused=true")
        room.send(Row(1, TICKS))
        song.complete()
        heard.expect("play, timeupdate 60.0, ended", "the end")
        room.send(Row(1, PAUSED or TICKS))
        room.send(Row(1, TICKS))
        song.finishSeek(0)
        heard.expect("timeupdate 0.0, play", "Play after the end")
        song.fail()
        heard.expect("error", "a failure")
        room.send(Row(1, PAUSED or TICKS))
        room.open(Row(1, TICKS))
        heard.expect("durationchange 60.0, play", "Play after a failure")
        room.send()
        check(!heard.ticking) { "the clock of a sound that left runs" }
        heard.expect("", "a sound that left")
        room.manager.granted = false
        room.open(Row(1, TICKS))
        heard.expect("durationchange 60.0, pause", "a refused focus")
        room.onDestroy()
    }

    private fun fastSeeks() {
        val heard = Heard { "1 $SONG" }
        val room = Room(reports = heard.reports)
        room.send(Row(1, PAUSED or TICKS))
        room.seek(1_000)
        room.seek(3_000)
        val song = MediaPlayer.latest
        song.told("", "a player that is not ready")
        song.prepare()
        check("seek 3000 closest" in song.calls && "seek 1000 closest" !in song.calls) { "ready: ${song.calls}" }
        song.finishSeek(3_000)
        heard.expect("durationchange 60.0, timeupdate 3.0", "ready")
        song.take()
        for (run in 1..2) {
            room.seek(2_000)
            check(song.take() == "seek 2000 closest") { "run $run while paused" }
            song.finishSeek(2_000)
            heard.expect("timeupdate 2.0", "run $run")
        }
        room.send(Row(1, TICKS))
        song.told("start", "Play after a move")
        room.connect()
        room.seek(9_000)
        song.finishSeek(9_000)
        val session = room.serviceIntent.getParcelableExtra<MediaSession.Token>("session")!!.session
        check(session.state?.position == 9_000L) { "the system controls are at ${session.state?.position}" }
        heard.expect("play, timeupdate 9.0", "a move while it plays")
        song.runs(1f)
        heard.expect("playing 9.0", "the sound at its new place")
        room.seek(8_000)
        song.runs(1f)
        song.runs(0f)
        heard.expect("", "a move on its way")
        song.finishSeek(8_000)
        song.runs(1f)
        heard.expect("timeupdate 8.0, playing 8.0", "a move that arrived")

        song.complete()
        song.take()
        room.seek(4_000)
        song.finishSeek(4_000)
        song.told("", "a finished sound waits")
        room.send(Row(1, PAUSED or TICKS))
        room.send(Row(1, TICKS))
        song.told("start", "Play after it")
        room.connect()
        room.press("Pause")
        song.take()
        room.seek(60_000)
        room.press("Play")
        check("seek 0 closest" in song.calls)
        song.finishSeek(60_000)
        song.told("", "the first move came to the end")
        song.finishSeek(0)
        song.told("start", "system Play after the player returned")
        room.onDestroy()
    }

    private fun replayAtEnd() {
        for (how in listOf("paused", "first bind", "before preparation")) {
            val heard = Heard { "1 $SONG" }
            val room = Room(reports = heard.reports)
            when (how) {
                "paused" -> {
                    val song = room.open(Row(1, PAUSED or TICKS, position = 60f))
                    song.finishSeek(60_000)
                    heard.expect("durationchange 60.0, timeupdate 60.0", "paused at the end")
                    room.send(Row(1, position = 60f))
                    check(MediaPlayer.latest !== song) { "the decoder kept its first seek at EOF" }
                    MediaPlayer.latest.prepare()
                }
                "first bind" -> room.open(Row(1, position = 60f))
                else -> {
                    room.send(Row(1))
                    room.seek(60_000)
                    MediaPlayer.latest.prepare()
                }
            }
            val song = MediaPlayer.latest
            check("seek 0 closest" in song.calls && "start" !in song.calls) { "$how: ${song.calls}" }
            song.finishSeek(0)
            song.told("start", how)
            room.onDestroy()
        }
    }

    /** `currentTime` moves the sound when its value changes, and neither starts nor stops it. */
    private fun boundTime() {
        val heard = Heard { "1 $SONG" }
        val room = Room(reports = heard.reports)
        val song = room.open(Row(1, PAUSED or TICKS, position = 3f))
        song.finishSeek(3_000)
        heard.expect("durationchange 60.0, timeupdate 3.0", "the first time")
        check("seek 3000 closest" in song.calls && song.position == 3_000) { "ready: ${song.calls}" }
        song.told("", "a paused sound that moves")
        room.send(Row(1, TICKS, position = 3f))
        val played = song.take()
        check(played.endsWith("start") && "seek" !in played) { "Play with the same time: $played" }
        room.send(Row(1, TICKS, position = 12.5f))
        val moved = song.take().split(' ').filter { it in setOf("seek", "12500", "start", "pause") }
        check(moved == listOf("seek", "12500")) { "a time while it plays: $moved" }
        song.finishSeek(12_500)
        heard.expect("play, timeupdate 12.5", "a time while it plays")
        room.send(Row(1, TICKS, volume = 0.5f, position = 12.5f))
        room.send(Row(1, TICKS))
        check("seek" !in song.take()) { "the same time, or none, moved the sound" }
        song.fail()
        room.send(Row(1, PAUSED or TICKS, position = 7f))
        val again = room.open(Row(1, TICKS, position = 7f))
        check("seek 7000 closest" in again.calls && again.calls.last() == "start") { "Play after a failure: ${again.calls}" }
        room.onDestroy()
    }

    /** The system's controls show the picture of the last address, and only once it is decoded. */
    private fun picture() {
        fun row(cover: String, volume: Float = 1f) =
            Row(1, volume = volume, payload = "$SONG\u0000Chapter one\u0000\u0000\u0000$cover")
        fun answer(found: Boolean) {
            val loaders = Thread.getAllStackTraces().keys.filter { it.name == "media-artwork" }
            ImageDecoder.answers.put(found)
            loaders.forEach(Thread::join)
            Handler.settle()
        }
        val room = Room()
        room.open(row("assets/one.png"))
        room.connect()
        val service = room.service
        check(ImageDecoder.asked.take() == "app_assets/one.png")
        check(service.notification.picture == null && service.notification.title == "Chapter one")
        answer(true)
        val side = 320f * room.resources.displayMetrics.density
        val first = service.notification.picture!!
        check(first.width == side.roundToInt() && first.height == (side / 2).roundToInt())
        val updates = service.updates
        for (step in 1..5) room.send(row("assets/one.png", step / 10f))
        check(service.updates == updates && ImageDecoder.asked.isEmpty()) { "a new volume loaded the picture again" }

        for (step in 1..2) room.send(row("app:/missing/two.png", step / 10f))
        check(service.notification.picture == null) { "the next sound kept the picture" }
        room.send(row("assets/three.png"))
        check(ImageDecoder.asked.take() == "app_assets/three.png")
        room.send(row(""))
        answer(true)
        check(service.notification.picture == null) { "a late picture came back" }
        room.send(row("assets/four.png"))
        check(ImageDecoder.asked.take() == "app_assets/four.png")
        answer(false)
        val shown = service.notification
        check(shown.picture == null && shown.title == "Chapter one") { "a broken picture: ${shown.title}, ${shown.picture?.width}" }
        room.onDestroy()
    }

    private fun remotePicture() {
        val limit = 16L * 1024 * 1024
        val artwork = MediaArtwork()
        val room = Room()
        var loaded = 0
        for (path in listOf("cover", "large", "old")) {
            val begun = CountDownLatch(1)
            val go = CountDownLatch(1)
            val sent = CompletableFuture<Long>()
            val server = HttpServer.create(InetSocketAddress(InetAddress.getLoopbackAddress(), 0), 0)
            server.createContext("/") { exchange ->
                val part = ByteArray(64 * 1024)
                var count = 0L
                try {
                    exchange.sendResponseHeaders(200, 0)
                    exchange.responseBody.write(part)
                    begun.countDown()
                    go.await()
                    while (path != "cover" && count < 4 * limit) {
                        exchange.responseBody.write(part)
                        count += part.size
                    }
                    exchange.close()
                } catch (_: IOException) {}
                sent.complete(count)
            }
            server.start()
            check(artwork.at(room, "http://127.0.0.1:${server.address.port}/$path") { loaded++ } == null)
            begun.await()
            if (path == "old") artwork.clear()
            val loaders = Thread.getAllStackTraces().keys.filter { it.name == "media-artwork" }
            go.countDown()
            // A loader that goes on by mistake gets an answer too, so that the checks below run.
            ImageDecoder.answers.put(path == "cover")
            loaders.forEach(Thread::join)
            Handler.settle()
            val count = sent.get()
            server.stop(0)
            ImageDecoder.answers.clear()
            if (path == "large") check(count in limit until 4 * limit) { "a file over the limit goes on: $count" }
            if (path == "old") check(count < limit) { "the old picture goes on loading: $count" }
            check(loaded == 1 && ImageDecoder.asked.poll() == if (path == "cover") "bytes" else null)
        }
    }

    private fun playAfterTheAppPaused() {
        val room = Room()
        val song = room.open(Row(1))
        room.connect()
        room.send(Row(1, PAUSED))
        song.told("start pause", "paused=true")
        room.press("Play")
        song.told("start", "system Play after paused=true")
        room.send(Row(1, PAUSED, volume = 0.5f))
        song.told("", "the same paused=true must not stop a system Play")
        room.send(Row(1))
        room.send(Row(1, PAUSED))
        song.told("pause", "a new paused=true")
        room.press("Play")
        room.press("Pause")
        room.send(Row(1))
        song.told("start pause start", "paused=false after a system Pause")
        room.onDestroy()
    }

    private fun silentOrCovered() {
        for (row in listOf(Row(1, MUTED), Row(1, volume = 0f), Row(1, COVERED))) {
            val room = Room()
            val song = room.open(Row(1))
            room.send(row)
            check(room.manager.focus == null) { "flags ${row.flags} volume ${row.volume} kept the controls" }
            room.onStop()
            song.told("start pause", "flags ${row.flags} volume ${row.volume}")
            room.onStart()
            room.send(Row(1))
            song.told("start", "heard again")
            check(room.manager.focus != null)
            room.onDestroy()
        }
    }

    private fun twoSounds() {
        val room = Room()
        val music = room.open(Row(1, payload = "$SONG\u0000Music\u0000\u0000"))
        room.connect()
        val ping = room.open(Row(1, payload = "$SONG\u0000Music\u0000\u0000"), Row(2))
        ping.told("start", "a second sound")
        music.told("start", "a second sound stopped the first")
        room.press("Pause")
        for (sound in listOf(music, ping)) sound.told("pause", "system Pause")
        room.press("Play")
        for (sound in listOf(music, ping)) sound.told("start", "system Play")
        ping.complete()
        room.onStop()
        Handler.settle()
        music.told("", "Home paused the music after a short sound")
        room.onDestroy()

        // The controls pass to the sound that plays on.
        val other = Room()
        val first = other.open(Row(1))
        val second = other.open(Row(1), Row(2, payload = "$SONG\u0000Second\u0000\u0000"))
        first.complete()
        Handler.settle()
        other.connect()
        check(other.service.notification.title == "Second")
        other.onStop()
        second.told("start", "Home paused the sound that took the controls")
        other.onDestroy()
    }

    private fun besideAVideo() {
        val clip = Clip { row(64) }
        val room = Room(clip)
        val song = room.open(Row(1))
        clip.player.prepare()
        check(clip.host.owns(clip.player)) { "a video that starts takes the controls" }
        song.told("start", "the video stopped the sound")
        clip.player.take()
        val ping = room.open(Row(1), Row(2))
        ping.told("start", "a sound beside the video")
        check(clip.host.owns(clip.player)) { "a sound took the controls of a video that plays" }
        clip.host.onPause()
        room.onStop()
        clip.told("", "Home paused the video")
        for (sound in listOf(song, ping)) sound.told("pause", "Home")
        room.onStart()
        clip.host.onResume()
        for (sound in listOf(song, ping)) sound.told("start", "return")
        room.service.onStartCommand(clip.context.serviceIntent, 0, 1)
        room.press("Pause")
        for (player in listOf(clip.player, song, ping)) player.told("pause", "system Pause of the video")
        Handler.settle()
        check(clip.host.owns(clip.player)) { "a silenced sound took the controls" }
        room.press("Play")
        for (player in listOf(clip.player, song, ping)) player.told("start", "system Play of the video")

        // A sound that waits for the return hears Pause as well.
        room.onStop()
        room.press("Pause")
        room.onStart()
        song.told("pause", "return after system Pause")
        room.press("Play")
        for (player in listOf(clip.player, song)) player.take()
        ping.take()
        clip.manager.focus!!.change(-3)
        clip.told("", "a notification of another app")
        for (sound in listOf(song, ping)) sound.told("", "a notification of another app")
        clip.manager.focus!!.change(-1)
        clip.told("pause", "focus loss")
        for (sound in listOf(song, ping)) sound.told("pause", "focus loss of the video")
        check(clip.manager.focus == null) { "a sound took the focus back from another app" }

        // A video that the app pauses leaves its controls to a sound that is heard.
        clip.row(65)
        clip.row(64)
        room.send(Row(1, PAUSED))
        room.send(Row(1))
        clip.row(65)
        clip.told("start pause", "the video plays and pauses again")
        Handler.settle()
        check(!clip.host.owns(clip.player) && clip.manager.focus != null) { "the sound left the controls to a paused video" }
        room.onStop()
        song.told("start", "Home paused the sound beside a paused video")
        room.onDestroy()
        clip.host.onDestroy()
    }

    private fun withoutFocus() {
        val room = Room()
        room.manager.granted = false
        val song = room.open(Row(1))
        song.told("", "a refused focus")
        room.manager.granted = true
        room.onStop()
        room.onStart()
        song.told("", "return after a refused focus")
        room.send(Row(1, PAUSED))
        room.send(Row(1))
        song.told("start", "Play after a refused focus")

        // The same for the system's Play, which a call refuses while the app is off screen.
        room.connect()
        room.onStop()
        room.press("Pause")
        room.manager.granted = false
        room.press("Play")
        room.manager.granted = true
        song.told("pause", "a refused system Play")
        room.onStart()
        song.told("", "return after a refused system Play")
        room.onDestroy()
    }

    private fun withoutService() {
        val room = Room()
        room.refuses = true
        val song = room.open(Row(1))
        song.told("start pause", "a refused service")
        check(!song.released && room.manager.focus == null)
        room.onStop()
        room.refuses = false
        room.onStart()
        song.told("start", "return after a refused service")
        room.onDestroy()
    }
}
