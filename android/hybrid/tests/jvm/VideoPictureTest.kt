package exact.android

import android.content.pm.PackageManager
import android.content.res.Configuration
import android.graphics.Rect
import android.graphics.SurfaceTexture
import android.media.MediaPlayer
import android.util.Rational
import android.view.Surface
import android.view.TextureView
import android.view.View
import android.widget.FrameLayout
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Plays Android's part in a small window that shows a video, and checks what the app hears. */
internal object VideoPictureTest {
    private const val PLAYING = 0
    private const val PAUSED = 1
    private const val STAYS = 1 shl 8

    private class Room(flags: Int = PLAYING, width: Int = 160, height: Int = 90, ready: Boolean = true) {
        val clip = VideoPlaybackTest.Clip { row(flags) }
        val activity = PictureActivity()
        private val page = FrameLayout(clip.context)
        val film: SceneNode = clip.scene.nodes.getValue(1)
        private val told = mutableListOf<String>()
        private var holds = false

        init {
            activity.bindPicture(clip.host, clip.scene, page, { holds = it }) { node, generation, event, value ->
                told += "$node.${generation - film.generation} ${NAMES[event - 58]} $value".trim()
            }
            activity.onStart()
            activity.onResume()
            clip.player.width = width
            clip.player.height = height
            if (ready) clip.player.prepare()
            clip.player.take()
        }

        /** Runs `requestPictureInPicture`, or `exitPictureInPicture` with 0. */
        fun command(node: Int) {
            val tail = ByteBuffer.allocate(8).order(ByteOrder.LITTLE_ENDIAN).putInt(0x45585050).putInt(node)
            tail.flip()
            activity.readPicture(tail)
            check(!tail.hasRemaining()) { "the reader left the tail" }
        }

        fun mode(small: Boolean) {
            activity.isInPictureInPictureMode = small
            activity.onPictureInPictureModeChanged(small, Configuration())
        }

        fun pause() {
            activity.onPause()
            clip.host.onPause()
        }

        fun resume() {
            activity.onResume()
            clip.host.onResume()
        }

        val stage get() = activity.content.getChildAt(0) as FrameLayout?
        private fun TextureView.listener() = surfaceTextureListener!!
        private val stageView get() = stage!!.getChildAt(0) as TextureView
        val pageView = clip.layout.getChildAt(0) as TextureView

        /** Android gives the small window its surface. */
        fun draw() = stageView.listener().onSurfaceTextureAvailable(SurfaceTexture(), 160, 90)

        /** A `TextureView` keeps its surface while the activity is stopped, unless the window goes too. */
        fun stop(surfaces: Boolean = true) {
            activity.onStop()
            if (surfaces) return
            stage?.let { stageView.listener().onSurfaceTextureDestroyed(SurfaceTexture()) }
            pageView.listener().onSurfaceTextureDestroyed(SurfaceTexture())
        }

        /** The person opens the app again. */
        fun comeBack(surfaces: Boolean = true) {
            activity.onStart()
            resume()
            if (!surfaces) pageView.listener().onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
        }

        /** Opens the window, with the video playing on through the pause. Returns the page's surface. */
        fun float(expectedCalls: String = ""): Surface {
            val own = clip.player.surface!!
            command(1)
            pause()
            clip.told("", "the way to the small window")
            hears("", "a window that is not open")
            repeat(2) { mode(true) }
            hears("1.0 enter", "an open window")
            draw()
            check(clip.player.surface !== own) { "the video stays on the page" }
            clip.told(expectedCalls, "a video on the small window")
            looksSmall(true)
            return own
        }

        fun looksSmall(small: Boolean, holds: Boolean = small) {
            check((page.visibility == View.GONE) == small) { "the page, small $small" }
            check(this.holds == holds) { "the size of the page, small $small" }
            check(activity.content.childCount == if (small) 1 else 0) { "the stage, small $small" }
        }

        fun hears(events: String, label: String) {
            val heard = told.joinToString()
            told.clear()
            check(heard == events) { "$label: expected <$events>, heard <$heard>" }
        }
    }

    private val NAMES = listOf("enter", "leave", "error")

    @JvmStatic
    fun main(args: Array<String>) {
        expands()
        closes()
        landsUnderAnotherPage()
        changesTheVideo()
        refusals()
        lacksTheFeature()
        if (VIDEO_POSTER) posterOnPage()
        followsTheApp()
        fitsTheVideo()
        println("VideoPictureTest passed")
    }

    /** The small window asks for a frame without ending the page's poster. */
    private fun posterOnPage() {
        val room = Room(PAUSED)
        val clip = room.clip
        room.pageView.surfaceTextureListener!!.onSurfaceTextureUpdated(SurfaceTexture())
        fun filmShows() = clip.canvas.filmShows!!(1)
        check(!filmShows())
        for (play in listOf(false, true)) {
            val own = room.float("seek 0 closest")
            check(!filmShows()) { "redrawing the paused frame dismissed the poster" }
            if (play) {
                clip.row(PLAYING)
                clip.told("start", "play in the small window")
            }
            room.mode(false)
            room.resume()
            room.hears("1.0 leave", "back from the small window")
            clip.told(if (play) "" else "seek 0 closest", "redraw on the page")
            check(clip.player.surface === own)
            check(filmShows() == play) { "the page returned with the wrong poster state" }
        }
        clip.host.onDestroy()
    }

    private fun expands() {
        for (resumesFirst in listOf(false, true)) {
            val room = Room()
            val own = room.float()
            if (resumesFirst) {
                room.activity.isInPictureInPictureMode = false
                room.resume()
            }
            room.mode(false)
            check(room.clip.player.surface === own) { "the video is not back on its page" }
            room.looksSmall(false, holds = !resumesFirst)
            if (!resumesFirst) room.resume()
            room.looksSmall(false)
            room.hears("1.0 leave", "a window that grew, resume first $resumesFirst")
            room.clip.told("", "a window that grew touches the player")
            room.pause()
            room.clip.told("pause", "the next way to another app")
            room.clip.host.onDestroy()
        }
    }

    private fun closes() {
        for ((stopsFirst, surfaces) in listOf(true to true, true to false, false to true, false to false)) {
            val label = "stop first $stopsFirst, surfaces stay $surfaces"
            val room = Room()
            room.float()
            val player = room.clip.player
            player.position = 7_000
            if (stopsFirst) {
                room.stop(surfaces)
                room.clip.told("", "a stop of the small window")
                check(!player.released) { "a stop took the player" }
            }
            room.mode(false)
            if (!stopsFirst) room.stop(surfaces)
            room.hears("1.0 leave", "a closed window, $label")
            check(player.released) { "a closed window keeps the player, $label" }
            room.looksSmall(false, holds = true)
            room.comeBack(surfaces)
            room.looksSmall(false)
            val next = MediaPlayer.latest
            check(next !== player) { "the film stays dead on its page, $label" }
            next.prepare()
            val calls = next.take()
            check("seek 7000 closest" in calls && calls.endsWith("start")) { "the film lost its place, $label: $calls" }
            room.pause()
            room.resume()
            check(MediaPlayer.latest === next) { "a second return opens another player" }
            room.hears("", "the return to the app")
            room.clip.host.onDestroy()
        }
    }

    /** The app opens another page over the video's page while the window is open. */
    private fun landsUnderAnotherPage() {
        for (way in listOf("expands", "expands after the resume", "closes", "stops, then closes")) {
            val room = Room()
            room.float()
            val (clip, player) = room.clip to room.clip.player
            player.position = 7_000
            clip.scene.roots = intArrayOf()
            clip.host.sync()
            when (way) {
                "expands" -> {
                    room.mode(false)
                    room.resume()
                }
                "expands after the resume" -> {
                    room.activity.isInPictureInPictureMode = false
                    room.resume()
                    room.mode(false)
                }
                "closes" -> {
                    room.mode(false)
                    room.stop()
                    room.comeBack()
                }
                else -> {
                    room.stop()
                    room.mode(false)
                    room.comeBack()
                }
            }
            room.hears("1.0 leave", "a window over another page that $way")
            check(player.released && MediaPlayer.latest === player) { "a film plays behind another page, $way" }
            clip.scene.roots = intArrayOf(1)
            clip.host.sync()
            (clip.layout.getChildAt(0) as TextureView).surfaceTextureListener!!
                .onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
            val next = MediaPlayer.latest
            check(next !== player) { "the film stays dead on its page, $way" }
            next.prepare()
            check("seek 7000 closest" in next.take()) { "the film lost its place, $way" }
            clip.host.onDestroy()
        }
    }

    /** The app floats another video while the window is open. */
    private fun changesTheVideo() {
        val room = Room()
        val clip = room.clip
        val first = clip.player
        clip.scene.nodes[2] = SceneNode(2).apply {
            kind = KIND_VIDEO
            y = 100f
            width = 100f
            height = 100f
        }
        clip.scene.roots = intArrayOf(1, 2)
        clip.row(PLAYING, file = "other.mp4", node = 2)
        val view = (0 until clip.layout.childCount).map(clip.layout::getChildAt).filterIsInstance<TextureView>()
            .single { it.surfaceTextureListener != null && it !== room.pageView }
        view.surfaceTextureListener!!.onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
        val second = MediaPlayer.latest
        second.width = 90
        second.height = 160
        second.prepare()
        second.take()
        val own = room.float()
        check(second.take() == "pause") { "the other video plays behind other apps" }
        val small = first.surface
        room.command(2)
        room.hears("1.0 leave, 2.0 enter", "another video in the window")
        check(first.surface === own && second.surface === small) { "the window shows the last video" }
        clip.told("pause", "the last video")
        check(second.take().endsWith("start")) { "the video in the window waits" }
        clip.host.onDestroy()
    }

    private fun refusals() {
        for (room in listOf(Room(ready = false), Room(STAYS), Room(width = 0, height = 0))) {
            room.command(1)
            room.hears("1.0 error InvalidStateError", "a video that cannot float")
            check(room.activity.picture == null) { "Android was asked" }
        }
        val hidden = Room()
        hidden.film.inert = true
        hidden.command(1)
        hidden.command(9)
        hidden.command(0)
        hidden.hears("", "an inert video, no video and no window")
        check(hidden.activity.picture == null && hidden.activity.sentBack == 0) { "Android was asked" }
        for ((answer, name) in listOf<Pair<() -> Boolean, String>>(
            { false } to "NotAllowedError",
            { throw IllegalStateException() } to "NotAllowedError",
            { throw IllegalArgumentException() } to "UnknownError",
        )) {
            val room = Room()
            room.activity.answer = answer
            room.command(1)
            room.hears("1.0 error $name", "a window that Android refuses")
            room.looksSmall(false)
            room.pause()
            room.clip.told("pause", "a refused video plays behind other apps")
        }
        val late = Room()
        late.command(1)
        late.pause()
        late.mode(false)
        late.hears("1.0 error NotAllowedError", "a window that never opened")
        late.clip.told("pause", "its video plays behind other apps")
    }

    private fun lacksTheFeature() {
        val room = Room()
        room.activity.offerPicture(1)
        room.activity.packageManager.lacks = setOf(PackageManager.FEATURE_PICTURE_IN_PICTURE)
        val told = try {
            room.activity.offerPicture(1)
            false
        } catch (_: LinkageError) {
            true
        }
        check(told) { "the engine offers what the device lacks" }
        room.command(1)
        room.hears("1.0 error NotSupportedError", "a device without the feature")
        check(room.activity.picture == null) { "Android was asked" }
    }

    /** The app goes on while its page is hidden. */
    private fun followsTheApp() {
        val room = Room()
        room.float()
        val clip = room.clip
        clip.row(PAUSED)
        clip.told("pause", "the app pauses the floating video")
        clip.row(PLAYING)
        clip.told("start", "the app plays it again")
        val floats = clip.player.surface
        clip.scene.roots = intArrayOf()
        clip.host.sync()
        check(!clip.player.released) { "a page that covers the video's page closes its player" }
        clip.row(PLAYING, file = "next.mp4")
        val next = MediaPlayer.latest
        check(clip.player.released && next.surface === floats) { "the next film is not in the window" }
        next.width = 100
        next.height = 100
        next.prepare()
        check(next.take().endsWith("start")) { "the next film waits" }
        check(room.activity.picture!!.aspect == Rational(100, 100)) { "the window keeps the last ratio" }
        clip.scene.nodes.remove(1)
        clip.host.sync()
        check(next.released && room.activity.sentBack == 1) { "a removed video keeps its window" }
        room.hears("", "a window that is still closing")

        for (closes in listOf<Room.() -> Unit>({ command(0) }, { this.clip.row(PLAYING or STAYS) })) {
            val other = Room()
            other.float()
            repeat(2) { other.closes() }
            check(other.activity.sentBack == 1) { "the app cannot close the window" }
            other.stop()
            other.mode(false)
            other.hears("1.0 leave", "a window that the app closed")
        }
        // The exit comes while the window opens.
        val hasty = Room()
        hasty.command(1)
        hasty.command(0)
        check(hasty.activity.sentBack == 0) { "a page went to the back" }
        hasty.mode(true)
        check(hasty.activity.sentBack == 1) { "the window stays" }
        hasty.hears("1.0 enter", "a window that closes at once")
    }

    private fun fitsTheVideo() {
        for ((size, ratio, place) in listOf(
            Triple(160 to 90, Rational(160, 90), Rect(0, 22, 100, 78)),
            Triple(1000 to 100, Rational(239, 100), Rect(0, 45, 100, 55)),
            Triple(100 to 1000, Rational(100, 239), Rect(45, 0, 55, 100)),
        )) {
            val room = Room(width = size.first, height = size.second)
            room.command(1)
            val asked = room.activity.picture!!
            check(asked.aspect == ratio) { "$size: ${asked.aspect}" }
            check(asked.source == place) { "$size: ${asked.source!!.run { "$left $top $right $bottom" }}" }
        }
    }
}
