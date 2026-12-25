package exact.android

import android.os.Handler
import android.os.Looper
import java.util.concurrent.Executor

internal const val PLAYER_REPORTS = true

internal object PlayerNative {
    @JvmStatic external fun report(
        handle: Long, revision: Long, node: Int, generation: Int, event: Int, seconds: Double, source: String, nowMs: Long,
    )
}

/**
 * The transport of the scene's players, with the reports that run the app's handlers on `owner`.
 * `stories` is that of its videos, if the app has any.
 */
internal fun playerReports(
    stories: StoryHost?, scene: SceneState, owner: Executor, handle: () -> Long, nowMs: () -> Long, drain: () -> Unit,
) = (stories ?: StoryHost()).apply {
    reports = PlayerReports { node, generation, event, seconds, source ->
        val revision = scene.revision
        owner.execute {
            val h = handle()
            if (h != 0L) {
                PlayerNative.report(h, revision, node, generation, event, seconds, source, nowMs())
                drain()
            }
        }
    }
}

/**
 * Turns what the players do into the events of a `video` or an `audio`, with the times in
 * milliseconds. What the app heard of a node stays while its source does, also when its player goes.
 */
internal class PlayerReports(
    private val send: (node: Int, generation: Int, event: Int, seconds: Double, source: String) -> Unit,
) {
    private val main = Handler(Looper.getMainLooper())
    private val players = HashMap<Int, Player>(4)

    /** `position` answers null while there is no player to ask. */
    fun watch(node: Int, generation: Int, source: String, flags: Int, position: () -> Int?) {
        val old = players[node]
        if (old?.generation == generation && old.source == source) return
        old?.rest()
        players[node] = Player(node, generation, source, flags and TICKS != 0, position)
    }

    fun drop(node: Int) {
        players.remove(node)?.rest()
    }

    /** A player that neither runs nor is `paused` waits off screen or with the app. That is no stop. */
    fun follow(node: Int, runs: Boolean, paused: Boolean) {
        val player = players[node] ?: return
        if (runs) player.plays() else player.rest()
        if (paused && !runs) player.stops()
    }

    /** Android let the player not start. */
    fun refuses(node: Int) {
        players[node]?.refuses()
    }

    fun loads(node: Int, length: Int) {
        players[node]?.loads(length)
    }

    /**
     * The app hears of a move once, when it arrives. A move of its own is news even to the time that
     * it knows, and that of a new player `back` to the last time is not.
     */
    fun moves(node: Int, to: Int, back: Boolean = false) {
        players[node]?.run {
            last = if (length > 0) minOf(to, length) else to
            if (goal < 0) goal = last
            if (!back) time = -1
        }
    }

    /** Of the moves that come during another one, Android makes only the last, if it goes elsewhere. */
    fun arrives(node: Int) {
        players[node]?.run {
            if (goal == last) last = -1
            goal = last
            tell()
        }
    }

    fun ends(node: Int) {
        players[node]?.ends()
    }

    fun fails(node: Int) {
        players[node]?.fails()
    }

    private inner class Player(
        val node: Int,
        val generation: Int,
        val source: String,
        val ticks: Boolean,
        val position: () -> Int?,
    ) : Runnable {
        /** The app heard `play`, and no `pause`, `ended` or `error` since. */
        var running = false
        var failed = false
        var ticking = false
        var length = 0
        var time = 0

        /** Where the player is going and where the last move goes, both inside the length, or -1. */
        var goal = -1
        var last = -1

        override fun run() {
            tell()
            main.postDelayed(this, TICK_MS)
        }

        fun plays() {
            if (!running) {
                running = true
                report(PLAY)
            }
            if (ticks && !ticking) {
                ticking = true
                main.postDelayed(this, TICK_MS)
            }
        }

        fun rest() {
            if (!ticking) return
            ticking = false
            main.removeCallbacks(this)
        }

        fun stops() {
            if (!running) return
            running = false
            tell()
            report(PAUSE)
        }

        fun refuses() {
            running = true
            stops()
        }

        fun ends() {
            rest()
            running = false
            tell(length)
            report(ENDED)
        }

        fun fails() {
            rest()
            running = false
            if (failed) return
            failed = true
            report(ERROR)
        }

        /** A new player is ready. A move that the last one was making is over. */
        fun loads(next: Int) {
            failed = false
            goal = -1
            last = -1
            if (next <= 0 || next == length) return
            length = next
            report(DURATION, next)
        }

        fun tell(known: Int = 0) {
            if (!ticks || (goal >= 0 && known == 0)) return
            val at = if (known > 0) known else try {
                // A playhead can pass the end by a few milliseconds.
                position()?.let { if (length > 0) minOf(it, length) else it }
            } catch (_: IllegalStateException) {
                null
            }
            if (at == null || at == time) return
            time = at
            report(TIME, at)
        }

        private fun report(event: Int, ms: Int = 0) = send(node, generation, event, ms / 1000.0, source)
    }

    internal companion object {
        const val PLAY = 52
        const val PAUSE = 53
        const val ENDED = 54
        const val ERROR = 55
        const val TIME = 56
        const val DURATION = 57

        /** `PLAYER_TICKS` in `android/hybrid/src/player.rs`. */
        private const val TICKS = 1 shl 8
        private const val TICK_MS = 250L
    }
}
