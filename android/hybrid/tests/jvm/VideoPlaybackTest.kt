package exact.android

import android.content.Context
import android.graphics.Rect
import android.graphics.SurfaceTexture
import android.media.AudioManager
import android.media.MediaPlayer
import android.media.session.MediaSession
import android.os.Handler
import android.view.TextureView
import android.view.View
import android.widget.FrameLayout
import java.io.File
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.file.Files

/** Sends `EXVD` rows to the video host and checks what its player is told. */
internal object VideoPlaybackTest {
    private const val PAUSED = 1
    private const val PLAYING = 0
    private const val LOOP = 1 shl 1
    private const val CONTROLS = 1 shl 5
    private const val BACKGROUND = 1 shl 6
    private const val TICKS = 1 shl 8

    class Clip(beforeShown: Clip.() -> Unit = { row(PAUSED) }) {
        val scene = SceneState()
        val context = Context().apply { resources.displayMetrics.density = 1f }
        val manager = AudioManager().also { context.services[AudioManager::class.java] = it }
        val layout = FrameLayout(context)
        val canvas = ExactCanvasView(context).apply { setSizeForTest(200, 200) }
        val host = ExactVideoHost(context, layout, scene, canvas) { it }
        lateinit var player: MediaPlayer
            private set
        private var source = ""
        /** What the app hears after `hear`. */
        val heard = Heard { "${scene.nodes.getValue(1).generation} $source" }

        init {
            layout.addView(canvas)
            scene.nodes[1] = SceneNode(1).apply {
                kind = KIND_VIDEO
                width = 100f
                height = 100f
            }
            beforeShown()
            show()
        }

        private fun show() {
            scene.roots = intArrayOf(1)
            host.sync()
            val view = layout.getChildAt(0) as TextureView
            view.surfaceTextureListener.onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
            player = MediaPlayer.latest
        }

        /** Takes the video off screen and back, which gives it another player. */
        fun leaveAndReturn(leaving: () -> Unit = host::sync, offScreen: () -> Unit = {}) {
            scene.roots = intArrayOf()
            leaving()
            offScreen()
            show()
        }

        fun row(
            flags: Int, volume: Float = 1f, rate: Float = 1f, position: Float = -1f, whole: Boolean = false,
            file: String = "clip.mp4",
        ) {
            val payload = if (':' in file) file else "https://example.org/$file"
            source = payload.substringBefore('\u0000')
            val src = payload.toByteArray()
            val tail = ByteBuffer.allocate(64 + src.size).order(ByteOrder.LITTLE_ENDIAN)
            tail.putInt(0x45585644).put(if (whole) 1 else 0).putInt(0).putInt(1)
            tail.putInt(1).putInt(flags).put(0).putFloat(volume).putFloat(rate).putFloat(position)
            tail.putInt(src.size).put(src).flip()
            host.applyTail(tail)
            check(!tail.hasRemaining()) { "the host left ${tail.remaining()} bytes of the row" }
            host.sync()
        }

        fun told(expected: String, label: String) {
            val calls = player.take()
            check(calls == expected) { "$label: expected <$expected>, got <$calls>" }
        }

        fun hear() {
            host.reports = heard.reports
        }
    }

    /** A video with every handler, and its player ready. */
    private fun heardClip(flags: Int) = Clip {
        hear()
        row(flags or TICKS)
    }.also { it.player.prepare() }

    @JvmStatic
    fun main(args: Array<String>) {
        backgroundStory()
        handoffAndExpiry()
        whilePaused()
        whilePlaying()
        afterTheEnd()
        replayFromTheEnd()
        beforePreparation()
        fromTheAppsFolders()
        insideAList()
        events()
        eventsOfALoop()
        eventsOfABrokenSource()
        eventsInTheBackground()
        eventsWithoutTimes()
        if (ExactVideoControls.ENABLED) {
            fromTheControls()
            levelsFromTheControls()
            eventsFromTheControls()
        }
        println("VideoPlaybackTest passed")
    }

    /** A picture behind the canvas cannot stretch, so its list stays still while it shows one. */
    private fun insideAList() {
        val clip = Clip()
        clip.scene.nodes.getValue(1).parentId = 2
        clip.scene.nodes[2] = SceneNode(2).apply { children = intArrayOf(1) }
        val still = clip.canvas.edges.behind.single()
        check(still(2) && !still(3)) { "the list that shows the video, and no other, stays still" }
        clip.leaveAndReturn { check(!still(2)) { "a list whose video is off screen stretches" } }
    }

    private fun events() {
        val clip = heardClip(PAUSED)
        val heard = clip.heard
        clip.player.finishSeek(0)
        heard.expect("durationchange 60.0", "a loaded video")
        clip.row(PLAYING or TICKS)
        for (ms in listOf(250, 250, 500)) heard.strike(clip.player, ms)
        heard.expect("play, timeupdate 0.25, timeupdate 0.5", "a playing video")
        clip.player.position = 600
        clip.row(PAUSED or TICKS)
        check(!heard.ticking) { "the clock of a paused video runs" }
        heard.expect("timeupdate 0.6, pause", "the last time comes before the pause")
        for (step in 1..2) {
            clip.row(PAUSED or TICKS)
            clip.row(PAUSED or TICKS, position = 2f)
            clip.player.finishSeek(2_000)
            heard.expect("timeupdate 2.0", "move $step to the same time")
        }
        clip.row(PLAYING or TICKS, position = 4f)
        heard.strike(clip.player, 2_100)
        clip.player.finishSeek(4_000)
        heard.expect("play, timeupdate 4.0", "the clock strikes before a move arrives")
        fun move(vararg goals: Float) = goals.forEach { clip.row(PLAYING or TICKS, position = it) }
        move(7f, 8f, 9f)
        clip.player.finishSeek(9_000)
        heard.strike(clip.player, 9_000)
        heard.expect("", "the first of several moves arrives")
        clip.player.finishSeek(9_000)
        heard.expect("timeupdate 9.0", "the last of several moves arrives")
        move(5f, 6f, 5f)
        clip.player.finishSeek(5_000)
        heard.expect("timeupdate 5.0", "a move back to the goal of the one under way")
        move(70f, 80f)
        clip.player.finishSeek(60_000)
        heard.expect("timeupdate 60.0", "two moves past the end")
        clip.row(PLAYING or TICKS, position = 0f)
        clip.leaveAndReturn()
        clip.player.prepare()
        heard.strike(clip.player, 250)
        heard.expect("timeupdate 0.25", "a move that the last player did not end")

        clip.player.complete()
        check(!heard.ticking) { "the clock of a finished video runs" }
        clip.row(PAUSED or TICKS)
        heard.expect("timeupdate 60.0, ended", "the end")
        clip.row(PLAYING or TICKS)
        clip.player.finishSeek(0)
        heard.expect("play, timeupdate 0.0", "Play after the end")

        // Leaving the app stops the player, and the return starts it. That is no stop of the video.
        clip.host.onPause()
        check(!heard.ticking) { "the clock runs in the background" }
        clip.host.onResume()
        check(heard.ticking) { "the clock stays off after the return" }
        heard.expect("", "the way to the background and back")
        clip.host.onPause()
        clip.row(PAUSED or TICKS)
        clip.host.onResume()
        heard.expect("pause", "a stop in the background")

        clip.row(PLAYING or TICKS)
        clip.player.position = 3_000
        clip.leaveAndReturn { check(!heard.ticking) { "the clock runs off screen" } }
        clip.player.prepare()
        heard.strike(clip.player, 100)
        clip.player.finishSeek(3_000)
        heard.expect("play, timeupdate 3.0", "the way off screen and back")
        clip.leaveAndReturn { clip.row(PAUSED or TICKS) }
        clip.player.prepare()
        clip.player.finishSeek(3_000)
        heard.expect("pause", "a stop off screen")
        clip.row(PLAYING or TICKS)
        clip.player.position = 3_100
        clip.leaveAndReturn { clip.row(PAUSED or TICKS) }
        heard.expect("play, timeupdate 3.1, pause", "the last time comes before a stop off screen")
        fun arrive(ms: Int, label: String) {
            heard.expect("", "$label, before it")
            clip.player.prepare()
            clip.player.finishSeek(ms)
            heard.expect("timeupdate ${ms / 1000.0}", label)
        }
        clip.leaveAndReturn { clip.row(PAUSED or TICKS, position = 30f) }
        arrive(30_000, "the end of a move off screen")
        clip.leaveAndReturn {
            clip.row(PAUSED or TICKS)
            clip.row(PAUSED or TICKS, position = 30f)
        }
        arrive(30_000, "the end of a move off screen to the same time")
        clip.row(PLAYING or TICKS)
        clip.leaveAndReturn { clip.row(PAUSED or TICKS, position = 31f) }
        heard.expect("play, pause", "a move and a stop off screen")
        arrive(31_000, "the end of that move")
        clip.row(PLAYING or TICKS)
        clip.leaveAndReturn(leaving = { clip.row(PAUSED or TICKS, position = 32f) })
        heard.expect("play, pause", "a move and a stop as the video leaves")
        arrive(32_000, "the end of a move as the video leaves")
        clip.leaveAndReturn { clip.scene.nodes.getValue(1).generation++ }
        clip.player.prepare()
        heard.expect("durationchange 60.0", "another node with the same source")
        clip.host.onDestroy()
    }

    private fun eventsOfALoop() {
        val clip = heardClip(LOOP)
        clip.heard.strike(clip.player, 60_005)
        clip.player.complete()
        clip.heard.strike(clip.player, 100)
        clip.heard.expect("durationchange 60.0, play, timeupdate 60.0, timeupdate 0.1", "a loop has no end")
        clip.row(PLAYING or TICKS)
        clip.heard.expect("", "a new loop")
        clip.host.onDestroy()
        check(!clip.heard.ticking) { "the clock runs after the Activity" }
    }

    private fun eventsOfABrokenSource() {
        val clip = heardClip(PLAYING)
        clip.heard.expect("durationchange 60.0, play", "a good source")
        clip.row(PLAYING or TICKS, file = "broken.mp4")
        check(!clip.heard.ticking) { "the clock of the last source runs" }
        MediaPlayer.latest.fail()
        clip.row(PLAYING or TICKS, file = "broken.mp4")
        clip.leaveAndReturn()
        clip.player.fail()
        clip.heard.expect("error", "a broken source, off screen and back")
        clip.leaveAndReturn()
        clip.player.prepare()
        clip.player.fail()
        clip.heard.expect("durationchange 60.0, play, error", "a source that loads and fails again")
        clip.row(PLAYING or TICKS)
        MediaPlayer.latest.prepare()
        clip.heard.expect("durationchange 60.0, play", "a good source after a broken one")
        clip.host.onDestroy()
    }

    private fun eventsInTheBackground() {
        val clip = heardClip(BACKGROUND)
        val service = PlaybackService()
        service.onStartCommand(clip.context.serviceIntent, 0, 1)
        fun press() = service.onStartCommand(service.notification.action.press.intent, 0, 2)
        clip.host.onPause()
        clip.player.position = 900
        press()
        clip.heard.expect("durationchange 60.0, play, timeupdate 0.9, pause", "Pause in the notification")
        press()
        clip.heard.expect("play", "Play in the notification")
        clip.manager.focus!!.change(-1)
        clip.heard.expect("pause", "another app that plays")
        service.onDestroy()
        clip.host.onDestroy()

        val refused = Clip {
            hear()
            manager.granted = false
            row(BACKGROUND or TICKS)
        }
        refused.player.prepare()
        refused.heard.expect("durationchange 60.0, pause", "a start that Android refuses")
        refused.host.onDestroy()
    }

    /** The clock runs only for an app that has a handler for the times. */
    private fun eventsWithoutTimes() {
        val clip = Clip {
            hear()
            row(PLAYING)
        }
        clip.player.prepare()
        check(!clip.heard.ticking) { "the clock runs without a handler" }
        clip.row(PLAYING, position = 5f)
        clip.player.finishSeek(5_000)
        clip.player.complete()
        clip.heard.expect("durationchange 60.0, play, ended", "a video without times")
        clip.host.onDestroy()
    }

    private fun backgroundStory() {
        val clip = Clip { row(64) }
        val player = clip.player
        player.prepare()
        player.take()
        clip.host.onPause()
        clip.told("", "Home paused the selected story")
        val view = clip.layout.getChildAt(0) as TextureView
        view.surfaceTextureListener.onSurfaceTextureDestroyed(SurfaceTexture())
        check(!player.released)
        val service = PlaybackService()
        service.onStartCommand(clip.context.serviceIntent, 0, 1)
        check(service.notification.title == "Reader" && clip.manager.focus != null)
        fun press(label: String) {
            val action = service.notification.action
            check(action.label == label)
            service.onStartCommand(action.press.intent, 0, 2)
        }
        press("Pause")
        check(clip.manager.focus == null)
        clip.told("pause", "notification Pause")
        val expiry = Handler.delayed.single()
        clip.row(64 or 128, file = "clip.mp4\u0000New title\u0000Reader\u0000")
        clip.told("", "a new title restarted the story")
        check(service.notification.title == "New title")
        check(Handler.delayed.single() === expiry) { "a new title extended the pause deadline" }
        press("Play")
        check(Handler.delayed.isEmpty())
        clip.told("start", "notification Play")
        view.surfaceTextureListener.onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
        clip.host.onResume()
        check(MediaPlayer.latest === player)
        clip.told("", "reattaching restarted the story")
        clip.host.onPause()
        view.surfaceTextureListener.onSurfaceTextureDestroyed(SurfaceTexture())
        clip.manager.focus!!.change(-1)
        check(service.stopped && clip.manager.focus == null)
        check(service.promotions == 1) { "background updates requested foreground service again" }
        service.onDestroy()
        view.surfaceTextureListener.onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
        clip.host.onResume()
        clip.told("pause", "focus loss must survive return")
        check(!clip.host.owns(player))
        clip.row(65)
        clip.row(64)
        clip.told("start", "explicit Play after focus loss")
        for ((flags, volume) in listOf(0 to 1f, 68 to 1f, 64 to 0f)) {
            clip.host.onPause()
            clip.row(flags, volume)
            check(!clip.host.owns(player))
            clip.told(if (flags == 0) "pause" else "volume 0.0,0.0 pause", "ineligible while hidden")
            clip.host.onResume()
            clip.told("start", "return after flags=$flags volume=$volume")
            clip.row(64)
            check(clip.host.owns(player))
            player.take()
        }
        clip.host.onDestroy()
        check(player.released)
        for ((flags, volume) in listOf(68 to 1f, 64 to 0f, 0 to 1f)) {
            val feed = Clip { row(flags, volume) }
            feed.player.prepare()
            feed.player.take()
            feed.host.onPause()
            feed.told("pause", "muted or unselected")
        }
    }

    private fun handoffAndExpiry() {
        val clip = Clip { row(64) }
        clip.manager.granted = false
        clip.player.prepare()
        check(!clip.host.owns(clip.player) && clip.context.serviceIntent == null)
        clip.manager.granted = true
        clip.row(65)
        clip.row(64)
        val first = clip.player
        val oldFocus = clip.manager.focus!!
        val service = PlaybackService()
        service.onStartCommand(clip.context.serviceIntent, 0, 1)
        val stale = service.notification.action.press.intent
        val next = MediaPlayer()
        val requests = mutableListOf<Boolean>()
        service.requested = 2
        check(clip.host.claim(clip.context, next, transport = requests::add))
        check(first.take().endsWith("start pause"))
        check(!service.stopped) { "the service stopped before the start for the next player" }
        clip.host.publish(clip.context, next, "next", 1f, true)
        service.onStartCommand(clip.context.serviceIntent, 0, 2)
        oldFocus.change(-1)
        service.onStartCommand(stale, 0, 3)
        check(requests.isEmpty() && clip.host.owns(next))
        clip.host.publish(clip.context, next, "next", 1f, false)
        val expiry = Handler.delayed.single()
        check(expiry.value == 300_000L)
        expiry.key.run()
        check(requests == listOf(false) && !clip.host.owns(next))
        service.onDestroy()
        check(Handler.delayed.isEmpty())
        clip.host.onDestroy()
    }

    private fun whilePaused() {
        val clip = Clip()
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 0 closest", "open")
        clip.row(PAUSED, volume = 0.2f, rate = 2f, position = 12.5f)
        clip.told("volume 0.2,0.2 seek 12500 closest", "levels and a time")
        clip.row(PAUSED, volume = 0.2f, rate = 2f, position = 12.5f)
        clip.row(PAUSED, volume = 0.2f, rate = 2f)
        clip.told("", "the same time, then none")
        clip.row(PLAYING, volume = 0.2f, rate = 2f)
        clip.told("start speed 2.0", "play")
    }

    private fun whilePlaying() {
        val clip = Clip()
        clip.player.prepare()
        clip.player.take()
        // The player has not reported either start yet.
        clip.row(PLAYING)
        clip.row(PAUSED)
        clip.row(PLAYING)
        clip.host.onPause()
        clip.host.onResume()
        clip.told("start pause start pause start", "a pause before the player reports its start")
        clip.player.playing = true
        clip.row(PLAYING, rate = 0.5f)
        clip.told("speed 0.5", "a new speed during playback")
        // A stream can still report the playback from before a pause.
        clip.row(PAUSED, rate = 0.5f)
        clip.row(PAUSED, rate = 2f)
        clip.told("pause", "a new speed after a pause")
        clip.row(PLAYING, rate = 2f)
        clip.told("start speed 2.0", "resume before the player reports the pause")
    }

    /** As in HTML, a video that reached its end stays stopped after a seek until the next Play. */
    private fun afterTheEnd() {
        val clip = Clip()
        clip.player.prepare()
        clip.row(PLAYING)
        clip.player.take()
        clip.player.complete()
        clip.row(PLAYING, position = 3f)
        clip.host.onPause()
        clip.host.onResume()
        clip.told("seek 3000 closest", "a new time after the end")
        clip.leaveAndReturn()
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 3000 closest", "back on screen")
        clip.row(PAUSED, position = 3f)
        clip.row(PLAYING, position = 3f)
        clip.told("start", "the next Play")
        clip.player.complete()
        clip.row(PLAYING, position = 5f)
        clip.leaveAndReturn()
        clip.row(PAUSED, position = 5f)
        clip.row(PLAYING, position = 5f)
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 5000 closest start", "Play while the next player prepares")
        clip.player.complete()
        clip.leaveAndReturn()
        clip.row(PAUSED, position = 5f)
        clip.row(PLAYING, position = 5f)
        clip.player.prepare()
        clip.told("volume 1.0,1.0 start", "a finished video starts over")
        clip.player.complete()
        clip.leaveAndReturn(offScreen = {
            clip.row(PAUSED, position = 5f)
            clip.row(PLAYING, position = 5f, whole = true)
        })
        clip.player.prepare()
        clip.told("volume 1.0,1.0 start", "Play in a whole snapshot while off screen")
        clip.player.complete()
        clip.row(PAUSED, position = 5f)
        clip.host.onPause()
        clip.row(PLAYING, position = 5f)
        clip.leaveAndReturn()
        clip.host.onResume()
        clip.player.prepare()
        clip.told("volume 1.0,1.0 start", "Play in the background before the surface is lost")
    }

    private fun replayFromTheEnd() {
        val clip = Clip { row(PLAYING) }
        clip.player.prepare()
        clip.player.take()
        for (millis in listOf(60_000, 75_000, 59_999)) {
            val target = millis / 1000f
            clip.player.complete()
            clip.row(PAUSED, position = target)
            clip.told("seek $millis closest", "seek after completion")
            clip.row(PLAYING, position = target)
            val replay = millis >= clip.player.duration
            clip.told(if (replay) "seek 0 start" else "start", "Play after seeking to $target")
        }
        fun playOffScreen(target: Float, expected: String) {
            clip.player.complete()
            clip.leaveAndReturn(offScreen = {
                clip.row(PAUSED, position = target)
                clip.row(PLAYING, position = target)
            })
            clip.player.prepare()
            clip.told("volume 1.0,1.0 $expected", "Play after seeking to $target off screen")
        }
        playOffScreen(75f, "start")
        playOffScreen(5f, "seek 5000 closest start")
    }

    private fun beforePreparation() {
        val clip = Clip()
        clip.row(PAUSED, volume = 0.5f, rate = 4f, position = 7f)
        // The app clears the time again as it starts playback.
        clip.row(PLAYING, volume = 0.5f, rate = 4f)
        clip.told("", "a player that is not ready")
        clip.player.prepare()
        clip.told("volume 0.5,0.5 seek 7000 closest start speed 4.0", "ready")
        clip.row(PLAYING, volume = 0.5f, rate = 4f, position = 7f)
        clip.told("seek 7000 closest", "the same time after the app cleared it")
        val below = Clip {
            row(PAUSED, position = 7f)
            row(PLAYING)
        }
        below.player.prepare()
        below.told("volume 1.0,1.0 seek 7000 closest start", "before the video is on screen")
        val leaving = Clip()
        leaving.row(PAUSED, position = 7f)
        leaving.row(PLAYING)
        leaving.leaveAndReturn()
        leaving.player.prepare()
        leaving.told("volume 1.0,1.0 seek 7000 closest start", "off screen before the player is ready")
        leaving.leaveAndReturn(
            leaving = { leaving.row(PAUSED, position = 9f, file = "next.mp4") },
            offScreen = { leaving.row(PLAYING, file = "next.mp4") },
        )
        leaving.player.prepare()
        leaving.told("volume 1.0,1.0 seek 9000 closest start", "another source as the video leaves")
    }

    private fun fromTheAppsFolders() {
        val storage = Files.createTempDirectory("exact-video").toFile()
        try {
            val clip = Clip()
            clip.context.storage = storage
            val data = File(storage, "files/data").apply { mkdirs() }
            File(data, "clip.mp4").writeText("a saved clip")
            File(storage, "files/clip.mp4").writeText("outside the folders")
            clip.row(PAUSED, file = "app:/data/clip.mp4")
            val opened = MediaPlayer.latest
            check(opened.source == "a saved clip" && !opened.released) { "a saved clip opened ${opened.source}" }
            // An image of this size is refused.
            val size = (16 shl 20) + 1
            RandomAccessFile(File(data, "long.mp4"), "rw").use { it.setLength(size.toLong()) }
            clip.row(PAUSED, file = "app:/data/long.mp4")
            check(MediaPlayer.latest.source?.length == size) { "a long clip did not open" }
            clip.hear()
            for (name in listOf("missing.mp4", "../clip.mp4")) {
                clip.row(PAUSED, file = "app:/data/$name")
                clip.heard.expect("error", name)
                val refused = MediaPlayer.latest
                check(refused !== opened && refused.source == null && refused.released) {
                    "$name opened ${refused.source}"
                }
            }
        } finally {
            storage.deleteRecursively()
        }
    }

    private fun fromTheControls() {
        val story = Clip { row(64 or CONTROLS) }
        story.player.prepare()
        val token = story.context.serviceIntent.getParcelableExtra<MediaSession.Token>("session")!!
        ExactVideoControls.latest.onSeekTo(12_000)
        story.player.finishSeek(11_900)
        check(token.session.state?.position == 11_900L) { "session at ${token.session.state?.position} after scrub" }
        story.host.onDestroy()

        val clip = Clip()
        clip.player.prepare()
        clip.row(PLAYING or CONTROLS)
        clip.player.take()
        val controls = ExactVideoControls.latest
        check(controls.readPlaying() == true) { "the controls offer Play during playback" }
        clip.player.playing = true
        controls.onTogglePlayPause()
        clip.told("pause", "Pause in the controls")
        check(controls.readPlaying() == false) { "the controls offer Pause after a pause" }
        controls.onTogglePlayPause()
        clip.told("start", "Play in the controls")
        clip.player.complete()
        controls.onSeekTo(4_000)
        clip.row(PAUSED or CONTROLS)
        clip.host.onPause()
        clip.row(PLAYING or CONTROLS)
        clip.host.onResume()
        clip.told("seek 4000 start", "an authored Play while the app is in the background")
        clip.player.complete()
        clip.host.onPause()
        controls.onTogglePlayPause()
        clip.host.onResume()
        clip.told("seek 0 start", "a tap on Play that arrives after the app pauses")
        clip.player.complete()
        controls.onSeekTo(4_000)
        controls.onSeekTo(60_000)
        controls.onTogglePlayPause()
        clip.told("seek 4000 seek 60000 seek 0 start", "scrub back to the end before Play")
    }

    private fun eventsFromTheControls() {
        val clip = heardClip(CONTROLS)
        val controls = ExactVideoControls.latest
        clip.player.position = 400
        controls.onTogglePlayPause()
        clip.row(PAUSED or CONTROLS or TICKS)
        clip.heard.expect("durationchange 60.0, play, timeupdate 0.4, pause", "Pause, which the app then writes")
        for (step in 1..2) {
            controls.onSeekTo(5_000)
            clip.player.finishSeek(4_900)
            clip.heard.expect("timeupdate 4.9", "move $step with the controls to the same time")
        }
        controls.onTogglePlayPause()
        clip.host.onPause()
        clip.host.onResume()
        clip.heard.expect("play", "Play, although the app has it paused")
        clip.host.onDestroy()
    }

    private fun levelsFromTheControls() {
        val clip = Clip()
        clip.player.prepare()
        clip.row(PAUSED or CONTROLS, volume = 0.2f, rate = 2f)
        clip.player.take()
        val controls = ExactVideoControls.latest
        controls.onTogglePlayPause()
        clip.told("start speed 2.0", "Play in the controls at the app's speed")
        controls.onToggleMute()
        controls.onToggleMute()
        clip.told("volume 0.0,0.0 volume 0.2,0.2", "sound off and on again in the controls")
    }
}

/** Stands in for the control bar and keeps what the host gave it. */
internal class ExactVideoControls(
    context: Context,
    rootLayout: FrameLayout,
    scene: SceneState,
    nodeId: Int,
    canvasView: ExactCanvasView,
    val onTogglePlayPause: () -> Unit,
    val onSeekTo: (Int) -> Unit,
    val onToggleMute: () -> Unit,
    val readPlaying: () -> Boolean?,
    readMuted: () -> Boolean,
    readCompleted: () -> Boolean,
    readPositionMs: () -> Int,
    readDurationMs: () -> Int,
) : VideoTouch {
    init {
        latest = this
    }

    override fun hitsBar(fromBottomDp: Float) = false
    override fun tap() {}
    fun syncGeometry(video: View, clip: Rect?) {}
    fun syncState() {}
    fun setInteractive(interactive: Boolean) {}
    fun onPlaybackCompleted() {}
    fun onLifecyclePause() {}
    fun onLifecycleResume() {}
    fun detach() {}

    companion object {
        const val ENABLED = true
        lateinit var latest: ExactVideoControls
    }
}
