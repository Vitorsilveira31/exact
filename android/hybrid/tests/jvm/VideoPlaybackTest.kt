package exact.android

import android.content.Context
import android.graphics.Canvas
import android.graphics.Rect
import android.graphics.SurfaceTexture
import android.media.AudioManager
import android.media.MediaPlayer
import android.media.session.MediaSession
import android.os.Handler
import android.view.Gravity
import android.view.TextureView
import android.view.View
import android.widget.FrameLayout
import java.io.File
import java.io.RandomAccessFile
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.nio.file.Files

internal const val VIDEO_PART_DIAGNOSTICS = true

/** Sends `EXVD` rows to the video host and checks what its player is told. */
internal object VideoPlaybackTest {
    private const val PAUSED = 1
    private const val PLAYING = 0
    private const val LOOP = 1 shl 1
    private const val CONTROLS = 1 shl 5
    private const val BACKGROUND = 1 shl 6
    private const val TICKS = 1 shl 11
    private const val STACKED = 1 shl 9
    private const val PART = 1 shl 10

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

        fun show() {
            scene.roots = intArrayOf(1)
            host.sync()
            val shown = layout.getChildAt(0)
            val view = (if (shown is FrameLayout) shown.getChildAt(0) else shown) as TextureView
            val place = view.layoutParams as FrameLayout.LayoutParams
            check(place.gravity == (Gravity.LEFT or Gravity.TOP)) { "a right-to-left window mirrors the video's place" }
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
            file: String = "clip.mp4", seek: Int? = null, node: Int = 1, part: ClosedRange<Double>? = null,
        ) {
            val payload = if (':' in file) file else "https://example.org/$file"
            source = payload.substringBefore('\u0000')
            val times = part?.run { "\u0000%016x\u0000%016x".format(start.toBits(), endInclusive.toBits()) }.orEmpty()
            val src = (payload + times).toByteArray()
            val tail = ByteBuffer.allocate(64 + src.size).order(ByteOrder.LITTLE_ENDIAN)
            tail.putInt(0x45585644).put(if (whole) 1 else 0).putInt(0).putInt(1)
            tail.putInt(node).putInt(if (part == null) flags else flags or PART).put(0).putFloat(volume).putFloat(rate).putFloat(position)
            tail.putInt(src.size).put(src).flip()
            host.applyTail(tail)
            check(!tail.hasRemaining()) { "the host left ${tail.remaining()} bytes of the row" }
            seek?.let { host.seek(node, it) }
            host.sync()
        }

        /** The time until the host looks for the end of the part. */
        val waits get() = Handler.delayed.singleOrNull { it.key is VideoPart }?.value

        /** Lets that look come with the playhead at [ms]. */
        fun reach(ms: Int) {
            player.position = ms
            val look = Handler.delayed.single { it.key is VideoPart }
            Handler.delayed.remove(look)
            look.key.run()
        }

        /** Runs `fastSeek` in a scene that changes nothing else. */
        fun seek(ms: Int) {
            host.seek(1, ms)
            host.sync()
        }

        fun told(expected: String, label: String) {
            val calls = player.take()
            check(calls == expected) { "$label: expected <$expected>, got <$calls>" }
        }

        /** The player went to [ms], and Play takes it from the end back to the start. */
        fun replays(ms: Int, label: String) {
            player.finishSeek(ms)
            told("", "$label, before the player is back")
            player.finishSeek(0)
            told("start", label)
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
        seekDuringReplay()
        beforePreparation()
        fastSeeks()
        fastSeeksWithoutAPlayer()
        fromTheAppsFolders()
        insideAList()
        events()
        eventsOfALoop()
        eventsOfABrokenSource()
        eventsInTheBackground()
        eventsWithoutTimes()
        if (VIDEO_ALPHA) stacked()
        if (VIDEO_PART) {
            onePart()
            oneAfterAnother()
            partsOffScreen()
            partsAtRest()
            unusablePart()
            removePart()
            resetParts()
            shortPartRow()
            partAtFileEnd()
            pauseDuringPartSeek()
        }
        if (VIDEO_POSTER) posters()
        if (ExactVideoControls.ENABLED) {
            fromTheControls()
            levelsFromTheControls()
            eventsFromTheControls()
        }
        println("VideoPlaybackTest passed")
    }

    /** A list stretches with its video, which draws in the recording of the list. */
    private fun insideAList() {
        fun list(flags: Int) = Clip { row(flags) }.apply {
            scene.nodes.getValue(1).parentId = 2
            scene.nodes[2] = SceneNode(2).apply { children = intArrayOf(1) }
        }
        val clip = list(PAUSED)
        val still = clip.canvas.edges.behind.single()
        check(!still(2)) { "a list that shows a video stays still" }
        clip.scene.nodes.getValue(1).opacity = 0.5f
        // The picture takes the end of a fade at once, here and behind the canvas.
        clip.canvas.samples = mapOf(1 to GestureController.TransformState().apply { opacityOverride = 0.2f })
        val row = Canvas()
        val paint = clip.canvas.videoPaint!!
        paint.inRow(clip.scene.nodes.getValue(1), row, 100f, 100f)
        paint.endFrame()
        check(row.ops.map { it.op } == listOf("saveLayerAlpha", "drawTextureLayer") && row.ops[0].alpha == 128) {
            "the video as it shows at rest: ${row.ops}"
        }
        // Another hole beside the list would show the picture that stays behind the canvas.
        val behind = clip.layout.getChildAt(0)
        clip.scene.nodes.getValue(1).opacity = 0.75f
        clip.host.sync()
        check(behind.alpha == 0f) { "a stretched video shows behind the canvas too" }
        // The next frame can skip the node, as an incoming preview does.
        clip.canvas.edges.finish()
        paint.endFrame()
        check(behind.alpha == 0.75f) { "after the stretch the video shows at ${behind.alpha}" }
        clip.leaveAndReturn {
            val left = Canvas()
            paint.inRow(clip.scene.nodes.getValue(1), left, 100f, 100f)
            check(left.ops.isEmpty()) { "a video off screen draws" }
        }

        clip.canvas.passThroughUnclaimedTouches = true
        check(still(2) && !still(3)) { "a world under the canvas would show the video twice" }
        if (ExactVideoControls.ENABLED) {
            check(list(PAUSED or CONTROLS).canvas.edges.behind.single()(2)) { "the bar above the canvas cannot stretch" }
            val pulled = list(PAUSED)
            val video = pulled.canvas.videoPaint!!
            video.inRow(pulled.scene.nodes.getValue(1), Canvas(), 100f, 100f)
            video.endFrame()
            pulled.row(PAUSED or CONTROLS)
            video.endFrame()
            check(ExactVideoControls.latest.alpha == 1f) { "a bar that comes during a pull stays unseen" }
        }
    }

    /** The page draws the frame itself, so it needs no layer for a hole and its list can stretch. */
    private fun stacked() {
        val clip = Clip { row(PLAYING) }
        val layers = clip.canvas.hardwareLayerAcquireCount
        clip.row(PLAYING or STACKED)
        check(layers == 1 && clip.canvas.hardwareLayerAcquireCount == 0) { "the layer of the canvas" }
        clip.scene.nodes.getValue(1).parentId = 2
        clip.scene.nodes[2] = SceneNode(2).apply { children = intArrayOf(1) }
        check(!clip.canvas.edges.behind.single()(2)) { "the list of a stacked video stays still" }
        fun saved(): Int {
            val page = Canvas()
            check(clip.canvas.videoPaint!!.stacked!!(clip.scene.nodes.getValue(1), page, 100f, 100f)) { "no stacked video" }
            return page.ops.count { it.op == "saveLayer" }
        }
        fun load() {
            MediaPlayer.latest.width = 100
            MediaPlayer.latest.height = 200
            MediaPlayer.latest.prepare()
        }
        check(saved() == 2) { "a view without a surface is not drawn, so it never gets one" }
        val view = (clip.layout.getChildAt(0) as FrameLayout).getChildAt(0) as TextureView
        view.surfaceTextureListener.onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
        check(saved() == 0) { "a video without a size draws" }
        load()
        check(saved() == 2) { "a loaded video draws its picture and its mask" }
        val drawn = clip.canvas.invalidateCount
        clip.row(PLAYING or STACKED, file = "next.mp4")
        check(saved() == 0 && clip.canvas.invalidateCount > drawn) { "the frame of the last file stays" }
        load()
        clip.row(PLAYING)
        check(clip.layout.getChildAt(0) is TextureView && clip.layout.childCount == 2) { "the holder stays behind an ordinary video" }
        check(!clip.canvas.videoPaint!!.stacked!!(clip.scene.nodes.getValue(1), Canvas(), 100f, 100f)) { "an ordinary video is drawn" }
        clip.row(PLAYING or STACKED)
        clip.host.onDestroy()
        check(clip.layout.childCount == 1) { "the holder outlives its video" }
    }

    /** A poster stays until the video has played or moved, and its player has drawn a frame. */
    private fun posters() {
        val clip = Clip()
        fun view() = clip.layout.getChildAt(0) as TextureView
        fun frame() = view().surfaceTextureListener.onSurfaceTextureUpdated(SurfaceTexture())
        fun expect(film: Boolean, label: String) =
            check(clip.canvas.filmShows!!(1) == film) { "$label: the ${if (film) "poster" else "film"} shows" }
        expect(false, "a video that loads")
        clip.player.prepare()
        frame()
        expect(false, "a paused video with its first frame")
        val drawn = clip.canvas.invalidateCount
        clip.row(PLAYING)
        expect(true, "a video that plays")
        check(clip.canvas.invalidateCount > drawn) { "the canvas keeps the poster over the film" }
        clip.row(PAUSED)
        expect(true, "a paused film")

        clip.row(PLAYING, file = "next.mp4")
        frame()
        MediaPlayer.latest.prepare()
        expect(false, "another file, after a late frame of the last one")
        frame()
        expect(true, "the first frame of the other file")
        MediaPlayer.latest.fail()
        expect(false, "a file that breaks")

        clip.row(PLAYING)
        MediaPlayer.latest.prepare()
        frame()
        MediaPlayer.latest.position = 3_000
        clip.leaveAndReturn { expect(false, "a row off screen") }
        clip.player.prepare()
        expect(false, "a row that returns, before its frame")
        frame()
        expect(true, "a row that returns")
        clip.leaveAndReturn { clip.row(PAUSED) }
        clip.player.prepare()
        frame()
        expect(true, "a paused film that returns")
        clip.leaveAndReturn { clip.scene.nodes.getValue(1).generation++ }
        clip.player.prepare()
        frame()
        expect(false, "another row with the same player")
        clip.row(PAUSED, position = 5f)
        expect(true, "a video that the app moves")
        view().surfaceTextureListener.onSurfaceTextureDestroyed(SurfaceTexture())
        expect(false, "a view that lost its surface")
        clip.host.onDestroy()

        val story = Clip { row(BACKGROUND) }
        story.player.prepare()
        val shown = story.layout.getChildAt(0) as TextureView
        val surfaces = shown.surfaceTextureListener
        surfaces.onSurfaceTextureUpdated(SurfaceTexture())
        story.host.onPause()
        surfaces.onSurfaceTextureDestroyed(SurfaceTexture())
        story.row(BACKGROUND or PAUSED)
        surfaces.onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
        story.host.onResume()
        check(MediaPlayer.latest === story.player && !story.canvas.filmShows!!(1)) { "a new surface has no frame yet" }
        // A MediaPlayer that has started seeks to its position when it gets a surface, also while it is paused.
        surfaces.onSurfaceTextureUpdated(SurfaceTexture())
        check(story.canvas.filmShows!!(1)) { "the poster covers a film that was paused in the background" }
        story.host.onDestroy()
    }

    private fun events() {
        val clip = heardClip(PAUSED)
        val heard = clip.heard
        clip.player.finishSeek(0)
        heard.expect("durationchange 60.0", "a loaded video")
        clip.row(PLAYING or TICKS)
        clip.player.position = 40
        clip.player.runs(1f)
        for (ms in listOf(250, 250, 500)) heard.strike(clip.player, ms)
        heard.expect("play, playing 0.04, timeupdate 0.25, timeupdate 0.5", "a playing video")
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
        // Android can report the end that the player reached before it went back.
        clip.player.complete()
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

    private fun partClip(flags: Int, part: ClosedRange<Double>) = Clip {
        hear()
        row(flags or TICKS, part = part)
    }.also { it.player.prepare() }

    /** A player has no end to set, so the host pauses it before the frame that starts there. */
    private fun onePart() {
        val clip = partClip(PLAYING, 2.0..5.0)
        val heard = clip.heard
        clip.told("volume 1.0,1.0 seek 2000 closest", "the start")
        clip.player.finishSeek(2_000)
        clip.told("start", "the player is at the start")
        check(clip.waits == 2_900L) { "the end is ${clip.waits} ms away" }
        clip.reach(4_000)
        check(clip.waits == 900L) { "after a pause for data the end is ${clip.waits} ms away" }
        clip.told("", "the middle")
        clip.reach(4_900)
        clip.told("pause", "the end")
        clip.row(PLAYING or TICKS, part = 2.0..5.0)
        clip.told("", "the video rests at the end")
        heard.expect("durationchange 60.0, play, timeupdate 2.0, timeupdate 5.0, ended", "one play")

        clip.row(PAUSED or TICKS, part = 2.0..5.0)
        clip.row(PLAYING or TICKS, part = 2.0..5.0)
        clip.told("seek 2000 closest", "Play at the end")
        clip.player.finishSeek(2_000)
        clip.told("start", "back at the start")
        heard.expect("play, timeupdate 2.0", "Play at the end")
        clip.seek(1_000)
        clip.told("seek 2000 closest", "a move to before the part")
        clip.player.finishSeek(2_000)
        clip.seek(30_000)
        clip.told("seek 4999 closest", "a move past the part")
        clip.player.finishSeek(4_999)
        clip.told("pause", "the end after that move")
        heard.expect("timeupdate 2.0, timeupdate 4.999, timeupdate 5.0, ended", "moves")

        clip.row(LOOP or TICKS, rate = 2f, part = 2.0..5.0)
        clip.told("seek 2000 closest", "a loop that is turned on at the end")
        clip.player.finishSeek(2_000)
        check(clip.player.take().startsWith("start")) { "the loop plays" }
        check(!clip.player.isLooping && clip.waits == 1_400L) { "at double speed the end is ${clip.waits} ms away" }
        heard.expect("play, timeupdate 2.0", "the loop starts")
        for (turn in 1..2) {
            clip.reach(4_800)
            clip.told("pause seek 2000 closest", "turn $turn")
            check(clip.waits == null) { "the host looks for the end before the player is back" }
            clip.player.runs(2f)
            clip.player.finishSeek(2_000)
            clip.told("start", "turn $turn goes on")
            clip.player.runs(2f)
            heard.expect("timeupdate 2.0, playing 2.0", "turn $turn has no end")
        }
        clip.host.onDestroy()
    }

    /** A new part starts when the one that plays ends. */
    private fun oneAfterAnother() {
        val clip = partClip(LOOP, 0.0..2.0)
        val heard = clip.heard
        clip.told("volume 1.0,1.0 start", "a part from the start of the file")
        clip.row(PLAYING or TICKS, part = 8.0..10.0)
        clip.told("", "a part waits for its turn")
        clip.reach(1_960)
        clip.told("pause seek 8000 closest", "its turn")
        clip.player.runs(1f)
        clip.player.finishSeek(8_000)
        clip.told("start", "the second part")
        clip.player.runs(1f)
        heard.expect("durationchange 60.0, play, timeupdate 2.0, ended, timeupdate 8.0, playing 8.0", "a jump")

        clip.row(PLAYING or TICKS, part = 10.0..12.0)
        clip.reach(9_960)
        clip.reach(10_003)
        clip.told("", "a part that starts at the end of the last one")
        check(clip.waits == 1_897L) { "the end of the third part is ${clip.waits} ms away" }
        heard.expect("timeupdate 10.0, ended", "the end of the second part")

        clip.row(PLAYING or TICKS, part = 20.0..22.0)
        clip.seek(21_000)
        clip.told("seek 21000 closest", "a move into the part that waits")
        clip.player.finishSeek(21_000)
        clip.row(PLAYING or TICKS, part = 30.0..32.0)
        clip.row(PLAYING or TICKS, part = 20.0..22.0)
        clip.reach(21_960)
        clip.told("pause", "a part that was taken back")
        heard.expect("timeupdate 21.0, timeupdate 22.0, ended", "the end of the last part")

        clip.row(PLAYING or TICKS, part = 50.0..70.0)
        clip.player.finishSeek(50_000)
        clip.told("seek 50000 closest start", "a new part at the end")
        check(clip.waits == null) { "the player ends the file by itself" }
        clip.row(PLAYING or TICKS)
        clip.player.complete()
        clip.told("seek 0", "the whole file after the end of the file")
        clip.player.finishSeek(0)
        clip.told("start", "the whole file")
        heard.expect("play, timeupdate 50.0, timeupdate 60.0, ended, timeupdate 0.0", "back to the whole file")
        clip.host.onDestroy()

        val whole = heardClip(LOOP)
        whole.row(LOOP or TICKS, part = 3.0..4.0)
        check(!whole.player.isLooping) { "the whole file ends for its first part" }
        whole.player.take()
        whole.player.complete()
        whole.told("seek 3000 closest", "the first part")
        whole.host.onDestroy()
    }

    /** The part and the one that waits stay while the app or the page is out of sight. */
    private fun partsOffScreen() {
        val clip = partClip(PLAYING, 2.0..5.0)
        clip.player.finishSeek(2_000)
        clip.player.take()
        clip.host.onPause()
        clip.reach(4_900)
        clip.told("pause", "Home")
        clip.player.position = 3_000
        clip.host.onResume()
        clip.told("start", "the return to the app")
        check(clip.waits == 1_900L) { "after the return the end is ${clip.waits} ms away" }

        clip.row(PLAYING or TICKS, part = 8.0..10.0)
        clip.leaveAndReturn()
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 3000 closest", "the return to the page")
        clip.player.finishSeek(3_000)
        clip.told("start", "the player is back at its place")
        clip.reach(4_900)
        clip.told("pause seek 8000 closest", "the part that waited")
        clip.player.finishSeek(8_000)
        clip.player.take()
        clip.reach(9_960)
        clip.leaveAndReturn()
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 9999 closest", "a video that ended off screen")
        clip.leaveAndReturn { clip.row(PLAYING or TICKS, part = 1.0..2.0) }
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 1000 closest", "a new part for it")
        clip.host.onDestroy()

        // The first part comes while the whole file plays, before the video leaves or as it does.
        for (early in listOf(true, false)) {
            val whole = heardClip(PLAYING)
            whole.player.position = 3_000
            val first = { whole.row(PLAYING or TICKS, part = 8.0..10.0) }
            if (early) first()
            whole.leaveAndReturn(if (early) whole.host::sync else first)
            whole.player.prepare()
            whole.told("volume 1.0,1.0 seek 3000 closest", "the return to the whole file, early $early")
            whole.player.finishSeek(3_000)
            whole.told("start", "the whole file goes on, early $early")
            whole.player.complete()
            whole.told("seek 8000 closest", "the first part, early $early")
            whole.host.onDestroy()
        }
    }

    private fun unusablePart() {
        for (part in listOf(70.0..80.0, 60.0..70.0, 4.0..3.0, 2.0..2.0)) {
            val clip = partClip(LOOP, part)
            clip.told("volume 1.0,1.0 start", "a loop outside the file $part")
            check(clip.player.isLooping && clip.waits == null)
            clip.host.onDestroy()
        }
    }

    private fun removePart() {
        val clip = partClip(LOOP, 2.0..5.0)
        clip.player.finishSeek(2_000)
        clip.player.take()
        clip.row(LOOP or TICKS)
        check(!clip.player.isLooping)
        clip.reach(4_900)
        clip.told("pause seek 0", "the whole file follows the part")
        clip.player.finishSeek(0)
        check(clip.player.isLooping && clip.waits == null) { "the player should loop the whole file" }
        clip.row(PAUSED or LOOP or TICKS, part = 3.0..6.0)
        clip.player.finishSeek(3_000)
        clip.row(LOOP or TICKS, part = 3.0..6.0)
        check(!clip.player.isLooping && clip.waits != null)
        clip.row(PAUSED or LOOP or TICKS)
        check(clip.player.isLooping && clip.waits == null) { "removing a part while pausing kept its timer" }
        clip.host.onDestroy()
    }

    private fun resetParts() {
        val clip = partClip(PLAYING, 2.0..5.0)
        clip.player.finishSeek(2_000)
        clip.row(TICKS, part = 6.0..7.0)
        clip.host.resetAll()
        check(clip.waits == null) { "the old part still has a timer" }
        clip.row(LOOP, whole = true)
        clip.show()
        clip.player.prepare()
        check(clip.player.isLooping)
        clip.host.onDestroy()
    }

    private fun shortPartRow() {
        for (file in listOf("clip.mp4", "clip.mp4\u0000", "clip.mp4\u0000bad!\u0000")) {
            val clip = Clip { row(LOOP or PART, file = file) }
            clip.player.prepare()
            check(clip.player.source == "https://example.org/clip.mp4" && clip.player.isLooping)
            clip.host.onDestroy()
        }
    }

    private fun partAtFileEnd() {
        for (flags in listOf(LOOP, PLAYING)) {
            val clip = partClip(flags, 50.0..60.0)
            clip.player.finishSeek(50_000)
            clip.player.take()
            clip.row(flags or TICKS, part = 2.0..5.0)
            clip.player.complete()
            clip.told("seek 2000 closest", "a queued part at the file end")
            clip.player.finishSeek(2_000)
            clip.told("start", "the queued part starts")
            clip.host.onDestroy()
        }
    }

    private fun pauseDuringPartSeek() {
        val part = 2.0..5.0
        val clip = partClip(PAUSED, part)
        clip.row(TICKS, part = part)
        clip.seek(3_000)
        clip.row(PAUSED or TICKS, part = part)
        clip.player.finishSeek(2_000)
        clip.player.finishSeek(3_000)
        clip.told("volume 1.0,1.0 seek 2000 closest seek 3000 closest", "Pause while the player moves")
        clip.row(PAUSED or TICKS, position = 5f, part = part)
        clip.player.finishSeek(4_999)
        clip.row(TICKS, position = 5f, part = part)
        clip.told("seek 4999 closest seek 2000 closest", "Play at the end of a part")
        clip.player.finishSeek(2_000)
        clip.told("start", "replay the part")
        clip.host.onDestroy()
    }

    private fun seekDuringReplay() {
        val clip = heardClip(PAUSED)
        clip.player.finishSeek(0)
        clip.seek(60_000)
        clip.player.finishSeek(60_000)
        clip.player.take()
        clip.row(TICKS)
        clip.seek(10_000)
        clip.host.onPause()
        clip.host.onResume()
        clip.player.finishSeek(0)
        clip.told("seek 0 seek 10000 closest", "a move during replay")
        clip.player.finishSeek(10_000)
        clip.told("start", "the last move wins")
        clip.heard.expect("durationchange 60.0, timeupdate 60.0, play, timeupdate 10.0", "the last move wins")
        clip.host.onDestroy()
    }

    private fun partsAtRest() {
        val clip = partClip(PAUSED, 2.0..5.0)
        clip.told("volume 1.0,1.0 seek 2000 closest", "a paused video shows its start")
        clip.player.finishSeek(2_000)
        clip.row(PAUSED or TICKS, part = 8.0..10.0)
        clip.told("seek 8000 closest", "a new part")
        clip.player.finishSeek(8_000)
        clip.told("", "the video stays paused")
        clip.row(PLAYING or TICKS, part = 1.0..3.0)
        clip.told("seek 1000 closest", "a new part with Play")
        clip.player.finishSeek(1_000)
        clip.told("start", "a new part with Play")
        clip.row(PLAYING or TICKS, part = 4.0..3.0)
        clip.reach(2_960)
        clip.told("pause seek 0", "an empty part selects the whole file")
        clip.player.finishSeek(0)
        clip.told("start", "the whole file")
        clip.row(PAUSED or TICKS)
        clip.row(PLAYING or TICKS, part = 20.0..30.0)
        clip.player.finishSeek(20_000)
        clip.player.take()
        clip.row(PAUSED or TICKS, part = 8.0..10.0)
        clip.told("pause seek 8000 closest", "Pause with a new part")
        clip.player.finishSeek(8_000)
        clip.told("", "the new part stays paused")
        clip.host.onDestroy()

        val other = partClip(PLAYING, 2.0..5.0)
        other.row(PLAYING or TICKS, file = "other.mp4", part = 7.0..9.0)
        MediaPlayer.latest.prepare()
        check(MediaPlayer.latest.take().endsWith("seek 7000 closest")) { "another file starts with its own part" }
        other.host.onDestroy()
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
            clip.told(if (replay) "seek 0" else "start", "Play after seeking to $target")
            if (replay) clip.replays(60_000, "Play after seeking to $target") else clip.player.finishSeek(millis)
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
        val unplayed = Clip { row(PAUSED, position = 60f) }
        unplayed.player.prepare()
        unplayed.told("volume 1.0,1.0 seek 60000 closest", "paused at its end from the start")
        unplayed.row(PLAYING, position = 60f)
        unplayed.told("seek 0", "the first Play")
        unplayed.replays(60_000, "the first Play")
        unplayed.row(PAUSED)
        unplayed.row(PAUSED, position = 60f)
        unplayed.row(PLAYING, position = 60f)
        unplayed.told("pause seek 60000 closest seek 0", "Play after a bound time at the end")
        unplayed.replays(60_000, "Play after a bound time at the end")
        unplayed.row(PAUSED, position = 60f)
        unplayed.player.take()
        unplayed.leaveAndReturn(offScreen = {
            unplayed.row(PAUSED, position = 75f)
            unplayed.row(PLAYING, position = 75f)
        })
        unplayed.player.prepare()
        unplayed.told("volume 1.0,1.0 start", "Play at the end off screen")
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

    private fun fastSeeks() {
        val clip = heardClip(PAUSED)
        val heard = clip.heard
        clip.player.finishSeek(0)
        clip.player.take()
        heard.expect("durationchange 60.0", "a loaded video")
        for (run in 1..2) {
            clip.seek(2_000)
            clip.told("seek 2000 closest", "run $run while paused")
            clip.player.finishSeek(2_000)
            heard.expect("timeupdate 2.0", "run $run")
        }
        clip.host.seek(9, 3_000)
        clip.host.sync()
        clip.told("", "a scene after it, and an id of no video")
        clip.row(PLAYING or TICKS, position = 9f, seek = 3_000)
        clip.told("seek 9000 closest start seek 3000 closest", "with Play and a bound time")
        clip.player.finishSeek(9_000)
        clip.player.finishSeek(3_000)
        heard.expect("play, timeupdate 3.0", "with Play and a bound time")

        clip.player.complete()
        clip.seek(4_000)
        clip.told("seek 4000 closest", "a finished video waits")
        clip.row(PAUSED or TICKS)
        clip.row(PLAYING or TICKS)
        clip.told("start", "Play after it")
        clip.row(PAUSED or TICKS)
        clip.seek(60_000)
        clip.row(PLAYING or TICKS)
        clip.told("pause seek 60000 closest seek 0", "Play at the end that a move reached")
        clip.replays(4_000, "Play at the end that a move reached")
        clip.seek(60_000)
        clip.told("seek 60000 closest", "a playing video ends")
        clip.host.onDestroy()
    }

    private fun fastSeeksWithoutAPlayer() {
        val clip = Clip {
            row(PAUSED)
            seek(5_000)
        }
        clip.seek(7_000)
        clip.row(PLAYING)
        clip.told("", "a player that is not ready")
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 7000 closest start", "ready")
        clip.player.position = 8_000
        clip.leaveAndReturn { clip.seek(1_000) }
        clip.player.prepare()
        clip.told("volume 1.0,1.0 seek 1000 closest start", "off screen")
        clip.row(PAUSED)
        clip.seek(60_000)
        clip.player.position = 59_900
        clip.leaveAndReturn()
        clip.player.prepare()
        clip.row(PLAYING)
        clip.told("volume 1.0,1.0 seek 60000 closest seek 0", "Play at the end after a return")
        clip.replays(60_000, "Play at the end after a return")
        clip.row(PLAYING, file = "next.mp4", seek = 6_000)
        MediaPlayer.latest.prepare()
        check(MediaPlayer.latest.take() == "volume 1.0,1.0 seek 6000 closest start") { "with another source" }
        clip.host.onDestroy()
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
        clip.player.finishSeek(0)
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
        clip.player.finishSeek(4_000)
        clip.told("seek 4000 start", "an authored Play while the app is in the background")
        clip.player.complete()
        clip.host.onPause()
        controls.onTogglePlayPause()
        clip.host.onResume()
        clip.told("seek 0", "a tap on Play that arrives after the app pauses")
        clip.player.finishSeek(0)
        clip.told("start", "a tap on Play that arrives after the app pauses")
        clip.player.complete()
        controls.onSeekTo(4_000)
        controls.onSeekTo(60_000)
        controls.onTogglePlayPause()
        clip.player.finishSeek(4_000)
        clip.told("seek 4000 seek 60000 seek 0", "scrub back to the end before Play")
        clip.player.finishSeek(0)
        clip.told("start", "scrub back to the end before Play")
        replayFromThePausedEnd()
        if (VIDEO_PART) {
            val part = partClip(PAUSED or CONTROLS, 2.0..5.0)
            part.player.take()
            ExactVideoControls.latest.onSeekTo(0)
            ExactVideoControls.latest.onSeekTo(4_000)
            // The picture before 4 s from which a player can start may lie before the part.
            part.told("seek 2000 closest seek 4000 closest", "a scrub in a part")
            part.host.onDestroy()
        }
    }

    /** A person can drag the bar of a video that never ended to its end. */
    private fun replayFromThePausedEnd() {
        val clip = heardClip(CONTROLS)
        val controls = ExactVideoControls.latest
        fun drag(to: Int) {
            controls.onTogglePlayPause()
            controls.onSeekTo(to)
            clip.player.finishSeek(to)
        }
        clip.player.finishSeek(0)
        clip.row(CONTROLS or TICKS, rate = 2f)
        clip.player.take()
        drag(30_000)
        controls.onTogglePlayPause()
        clip.told("pause seek 30000 start", "Play in the middle")
        drag(60_000)
        check(controls.readCompleted()) { "the bar at the end offers no replay" }
        clip.heard.expect(
            "durationchange 60.0, play, pause, timeupdate 30.0, play, pause, timeupdate 60.0", "a drag to the end",
        )
        controls.onTogglePlayPause()
        controls.onTogglePlayPause()
        controls.onTogglePlayPause()
        clip.told("pause seek 60000 seek 0", "Play, Pause and Play before the player is back")
        check(controls.readPlaying() == true) { "the bar offers Play during the way back" }
        clip.player.finishSeek(0)
        clip.told("start", "a replay")
        clip.heard.strike(clip.player, 250)
        clip.heard.expect("play, pause, play, timeupdate 0.0, timeupdate 0.25", "a replay goes on from zero")
        drag(60_000)
        controls.onTogglePlayPause()
        controls.onTogglePlayPause()
        clip.player.finishSeek(0)
        clip.told("pause seek 60000 seek 0", "Pause during the way back")
        controls.onTogglePlayPause()
        clip.told("start", "Play at the start")
        clip.host.onDestroy()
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
    val readCompleted: () -> Boolean,
    readPositionMs: () -> Int,
    readDurationMs: () -> Int,
) : VideoTouch {
    var alpha = 1f
        private set

    init {
        latest = this
    }

    override fun hitsBar(fromBottomDp: Float) = false
    override fun tap() {}
    fun syncGeometry(video: View, clip: Rect?) {
        alpha = video.alpha
    }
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
