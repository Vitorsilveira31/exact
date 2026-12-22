package exact.android

import android.content.Context
import android.media.MediaPlayer
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Sends `ExactAudioHost` the lists of a session and reads what its players were told. */
object AudioHostTest {
    private const val PAUSED = 1
    private const val LOOP = 1 shl 1
    private const val MUTED = 1 shl 2
    private const val BUNDLED = 1 shl 4
    private const val COVERED = 1 shl 6
    private const val SONG = "https://example.com/song.mp3?token=secret"

    private class Row(val flags: Int, val volume: Float = 1f, val rate: Float = 1f, val src: String = SONG)

    private val context = object : Context() {
        override fun getCacheDir() = File("cache")
        override fun getFilesDir() = File("files")
    }
    private val host = ExactAudioHost(context) { it }

    @JvmStatic
    fun main(args: Array<String>) {
        host.setOnScreen(true)
        send(Row(0, volume = 0.5f, rate = 1.5f))
        val song = MediaPlayer.made.single()
        expect(song, "web $SONG")
        song.prepared()
        expect(song, "volume 0.5", "loop false", "start", "speed 1.5")

        send(Row(0, volume = 0.25f, rate = 1.5f))
        expect(song, "volume 0.25", "loop false")
        for (hide in listOf<(Boolean) -> Unit>(
            { send(Row(if (it) COVERED else 0, rate = 1.5f)) },
            { host.setOnScreen(!it) },
            { send(Row(if (it) PAUSED else 0, rate = 1.5f)) },
        )) {
            hide(true)
            expect(song, "volume 1.0", "loop false", "pause")
            hide(false)
            expect(song, "volume 1.0", "loop false", "start")
        }

        // A sound that ended waits until the app pauses it and plays it again.
        song.complete()
        host.setOnScreen(false)
        host.setOnScreen(true)
        expect(song, "volume 1.0", "loop false", "volume 1.0", "loop false")
        send(Row(PAUSED, rate = 1.5f))
        send(Row(LOOP or MUTED, rate = 1.5f))
        expect(song, "volume 1.0", "loop false", "volume 0.0", "loop true", "start")

        send(Row(0, src = "app:/assets/wind.ogg"))
        expect(song, "release")
        val wind = MediaPlayer.made.last()
        expect(wind, "asset")
        send(Row(PAUSED, src = "app:/assets/wind.ogg"))
        wind.prepared()
        expect(wind, "volume 1.0", "loop false")
        check(!wind.playing) { "a paused sound must stay silent when it is ready" }
        wind.fail()
        send(Row(0, src = "app:/assets/wind.ogg"))
        expect(wind, "release")

        send(Row(0 or BUNDLED, src = "assets/rain.wav"))
        val rain = MediaPlayer.made.last()
        rain.prepared()
        send()
        expect(rain, "asset", "volume 1.0", "loop false", "start", "release")

        // A scene that is dropped takes its sounds along, also one that is not ready yet.
        send(Row(0))
        val dropped = MediaPlayer.made.last()
        host.clear()
        dropped.prepared()
        expect(dropped, "web $SONG", "release")
        send(Row(0))
        val again = MediaPlayer.made.last()
        again.prepared()
        send()
        expect(again, "web $SONG", "volume 1.0", "loop false", "start", "release")

        val players = MediaPlayer.made.size
        for (src in listOf("file:///data/song.mp3", "app:/data/missing.mp3", "app:/assets/../song.mp3")) send(Row(0, src = src))
        check(MediaPlayer.made.drop(players).all { it.calls == listOf("release") }) { "a refused source opens nothing" }

        val other = ByteBuffer.allocate(8)
        host.applyTail(other)
        check(other.position() == 0) { "another tail must stay unread" }
        println("AudioHostTest passed")
    }

    private fun send(vararg rows: Row) {
        val buf = ByteBuffer.allocate(1024).order(ByteOrder.LITTLE_ENDIAN)
        buf.putInt(0x45584155).putInt(rows.sumOf { 24 + it.src.length })
        for (row in rows) {
            buf.putInt(7).putInt(1).putInt(row.flags).putFloat(row.volume).putFloat(row.rate)
            buf.putInt(row.src.length).put(row.src.toByteArray())
        }
        buf.flip()
        host.applyTail(buf)
        check(!buf.hasRemaining()) { "the host reads its list to the end" }
    }

    /** The calls since the last look. */
    private fun expect(player: MediaPlayer, vararg calls: String) {
        check(player.calls == calls.toList()) { "expected ${calls.toList()}, got ${player.calls}" }
        player.calls.clear()
    }
}
