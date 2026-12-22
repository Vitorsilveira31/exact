package exact.android

import android.content.Context
import android.graphics.SurfaceTexture
import android.media.MediaPlayer
import android.view.TextureView
import android.widget.FrameLayout
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Sends `EXVD` rows to the video host and checks what its player is told. */
internal object VideoPlaybackTest {
    private const val PAUSED = 1
    private const val PLAYING = 0

    private class Clip {
        private val scene = SceneState()
        private val context = Context().apply { resources.displayMetrics.density = 1f }
        private val layout = FrameLayout(context)
        private val canvas = ExactCanvasView(context).apply { setSizeForTest(200, 200) }
        val host = ExactVideoHost(context, layout, scene, canvas) { it }
        val player: MediaPlayer

        init {
            layout.addView(canvas)
            scene.nodes[1] = SceneNode(1).apply {
                kind = KIND_VIDEO
                width = 100f
                height = 100f
            }
            scene.roots = intArrayOf(1)
            row(PAUSED)
            val view = layout.getChildAt(0) as TextureView
            view.surfaceTextureListener.onSurfaceTextureAvailable(SurfaceTexture(), 100, 100)
            player = MediaPlayer.latest
        }

        fun row(flags: Int, volume: Float = 1f, rate: Float = 1f, position: Float = -1f) {
            val src = "https://example.org/clip.mp4".toByteArray()
            val tail = ByteBuffer.allocate(64 + src.size).order(ByteOrder.LITTLE_ENDIAN)
            tail.putInt(0x45585644).put(0).putInt(0).putInt(1)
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
    }

    @JvmStatic
    fun main(args: Array<String>) {
        whilePaused()
        whilePlaying()
        beforePreparation()
        println("VideoPlaybackTest passed")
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
        clip.row(PLAYING)
        clip.player.take()
        clip.player.playing = true
        clip.row(PLAYING, rate = 0.5f)
        clip.told("speed 0.5", "a new speed during playback")
        // A stream can still report the playback from before a pause.
        clip.row(PAUSED, rate = 0.5f)
        clip.row(PAUSED, rate = 2f)
        clip.told("pause", "a new speed after a pause")
        clip.row(PLAYING, rate = 2f)
        clip.told("start speed 2.0", "resume before the player reports the pause")
        clip.host.onPause()
        clip.host.onResume()
        clip.told("pause start", "a trip to the background")
        clip.player.complete()
        clip.row(PLAYING, rate = 1f, position = 3f)
        clip.told("seek 3000 closest", "a new time after the end")
    }

    private fun beforePreparation() {
        val clip = Clip()
        clip.row(PLAYING, volume = 0.5f, rate = 4f, position = 7f)
        clip.told("", "a player that is not ready")
        clip.player.prepare()
        clip.told("volume 0.5,0.5 seek 7000 closest start speed 4.0", "ready")
    }
}
