package exact.android

import android.media.MediaPlayer
import android.os.Handler

/** What the app hears of one player. `from` answers the generation and the source that it has now. */
internal class Heard(private val from: () -> String) {
    private val names = listOf("play", "pause", "ended", "error", "timeupdate", "durationchange")
    private val told = mutableListOf<String>()

    val reports = PlayerReports { node, generation, event, seconds, source ->
        check(node == 1 && "$generation $source" == from()) { "an event of node $node, $generation $source" }
        val name = if (event == PlayerReports.PLAYING) "playing" else names[event - PlayerReports.PLAY]
        told += if (event < PlayerReports.TIME) name else "$name $seconds"
    }

    /** Whether the clock of the `timeupdate` events runs. */
    val ticking get() = Handler.delayed.any { it.value == 250L }

    /** Lets the clock strike with the playhead at `ms`. */
    fun strike(player: MediaPlayer, ms: Int) {
        player.position = ms
        val tick = Handler.delayed.single { it.value == 250L }
        Handler.delayed.remove(tick)
        tick.key.run()
    }

    /** The events since the last look. */
    fun expect(expected: String, label: String) {
        val events = told.joinToString()
        told.clear()
        check(events == expected) { "$label: expected <$expected>, heard <$events>" }
    }
}
