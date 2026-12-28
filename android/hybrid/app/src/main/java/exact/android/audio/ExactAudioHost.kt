package exact.android

import android.content.Context
import android.media.AudioAttributes
import android.media.MediaPlayer
import android.util.Log
import java.nio.ByteBuffer
import kotlin.math.roundToInt

internal const val EXACT_AUDIO = true

/** Holds the sounds of the scene, so an activity without an `audio` has no field for them. */
open class AudioActivity : HapticActivity() {
    @JvmField internal var audio: ExactAudioHost? = null

    /** `stories` is the transport of the scene's videos, if the app has any. */
    internal fun bindAudio(stories: StoryHost?, address: (String) -> String) {
        audio = ExactAudioHost(this, stories ?: StoryHost(), address)
    }

    internal fun applyAudio(tail: ByteBuffer) {
        audio?.applyTail(tail)
    }

    internal fun clearAudio() {
        audio?.clear()
    }

    override fun onStart() {
        super.onStart()
        audio?.setOnScreen(true)
    }

    override fun onStop() {
        audio?.setOnScreen(false)
        super.onStop()
    }

    override fun onDestroy() {
        clearAudio()
        super.onDestroy()
    }
}

/** Not a member of the activity, whose methods R8 keeps also in an app that never calls them. */
internal fun AudioActivity.seekAudio(node: Int, ms: Int) {
    audio?.seek(node, ms)
}

/**
 * Plays the scene's `audio` elements. They draw nothing, so each is a `MediaPlayer` that lives as
 * long as its node keeps the same source. A sound plays while the page and the dialog that hold it
 * and the app are on screen, and then goes on from where it stopped. The sound that has the
 * system controls plays on when the app leaves the screen.
 */
internal class ExactAudioHost(
    internal val context: Context,
    private val stories: StoryHost,
    internal val address: (String) -> String,
) {
    internal class Sound(val node: Int, val generation: Int, val src: String) {
        // The element's `id` and the number of its moves, in an app that reads how loud it plays.
        var id = ""
        var moves = 0
        var player: MediaPlayer? = null
        var prepared = false
        var started = false
        var played = false
        var ended = false
        var flags = PAUSED
        var volume = 1f
        var rate = 1f
        var appliedRate = 1f
        /** The source, and after it the title, artist and album that the app set. */
        var payload = src
        /** What the system controls asked for, until the app changes `paused`. */
        var userPaused: Boolean? = null
        /** The bound `currentTime` in seconds, or -1. */
        var position = -1f
        /** The millisecond that the player goes to when it is ready, or -1. */
        var goal = -1
        /** A move left the stopped sound at its end, where Play starts it over. */
        var atEnd = false
        var seeking: PlayerMoves? = null

        fun has(flag: Int): Boolean = flags and flag != 0
        val audible get() = volume > 0f && !has(MUTED)
        val wanted get() = !(userPaused ?: has(PAUSED))
        val stopped get() = ended || has(COVERED) || !wanted
        // Only an `audio` plays a bundled file by its `app:` address.
        val bundled get() = has(BUNDLED) || src.startsWith("app:/assets/")
    }

    internal val sounds = HashMap<Int, Sound>(4)
    internal var onScreen = false
        private set
    private val reports get() = stories.reports

    init {
        if (BACKGROUND_PLAYBACK) stories.follow(::lead, ::system)
    }

    /** Reads the optional `EXAU` list of `android/hybrid/src/audio.rs`. It names every `audio`. */
    fun applyTail(buf: ByteBuffer) {
        val start = buf.position()
        if (buf.remaining() < 4 || buf.int != AUDIO_TAIL_MAGIC) {
            buf.position(start)
            return
        }
        val size = if (buf.remaining() < 4) -1 else buf.int
        check(size in 0..buf.remaining()) { "invalid EXAU list size $size" }
        val end = buf.position() + size
        val gone = HashSet(sounds.keys)
        while (buf.position() < end) {
            check(end - buf.position() >= if (MEDIA_SEEK) 28 else 24) { "truncated EXAU row" }
            val node = buf.int
            val generation = buf.int
            val flags = buf.int
            val volume = buf.float
            val rate = buf.float
            val position = if (MEDIA_SEEK) buf.float else -1f
            val length = buf.int
            check(length in 0..end - buf.position()) { "invalid EXAU src length $length" }
            val payload = String(ByteArray(length).also(buf::get), Charsets.UTF_8)
            val id = if (PLAYBACK_LEVEL) String(ByteArray(buf.int).also(buf::get), Charsets.UTF_8) else ""
            val src = if (BACKGROUND_PLAYBACK) payload.substringBefore('\u0000') else payload
            val old = sounds[node]
            val sound = if (old?.generation == generation && old.src == src) old else Sound(node, generation, src)
            // Playing again starts a sound that ended over, and opens one that failed.
            val plays = sound.has(PAUSED) && flags and PAUSED == 0
            if (plays) sound.ended = false
            if ((sound.flags xor flags) and PAUSED != 0) sound.userPaused = null
            if (PLAYBACK_LEVEL) sound.id = id
            sound.payload = payload
            sound.flags = flags
            sound.volume = volume
            sound.rate = rate
            val moved = sound.position != position
            sound.position = position
            if (moved) aim(sound)
            if (sound !== old) {
                old?.let(::release)
                sounds[node] = sound
                open(sound)
            } else if (plays && sound.player == null) {
                if (sound.goal < 0) aim(sound)
                open(sound)
            }
            if (MEDIA_SEEK) move(sound)
            sync(sound)
            gone.remove(node)
        }
        for (node in gone) sounds.remove(node)?.let(::release)
    }

    /** Makes the bound `currentTime` the next move. */
    private fun aim(sound: Sound) {
        if (sound.position >= 0f) sound.goal = (sound.position * 1000.0).roundToInt()
    }

    /** Moves a sound, as soon as its player is ready, and does not start it. */
    fun seek(node: Int, ms: Int) {
        val sound = sounds[node] ?: return
        sound.goal = ms
        move(sound)
    }

    private fun move(sound: Sound, restart: Boolean = false) {
        val player = sound.player?.takeIf { sound.prepared && (restart || sound.goal >= 0) } ?: return
        val requested = sound.goal
        sound.goal = -1
        try {
            val length = player.duration
            val replay = restart || length in 1..requested && !sound.started && !sound.stopped
            val to = if (replay) 0 else requested
            sound.atEnd = length in 1..to
            // Before the first start Android can acknowledge zero and still play from
            // the previous seek, even if it was the end. A new decoder starts at zero.
            if (to == 0 && !sound.played && sound.seeking != null) {
                stories.releaseStory(player)
                player.release()
                sound.prepared = false
                sound.seeking = null
                sound.goal = 0
                open(sound)
                return
            }
            val moves = sound.seeking ?: PlayerMoves().also { sound.seeking = it }
            if (to == 0 && !sound.started) moves.waitToStart = true
            moves.go(if (length > 0) minOf(to, length) else to)
            if (PLAYER_REPORTS) reports?.moves(sound.node, to)
            player.seekTo(to.toLong(), MediaPlayer.SEEK_CLOSEST)
            if (PLAYBACK_LEVEL) sound.moves++
        } catch (e: RuntimeException) {
            fail(sound, "refused ${e.javaClass.simpleName}")
        }
    }

    fun setOnScreen(value: Boolean) {
        onScreen = value
        for (sound in sounds.values) sync(sound)
    }

    /** Lets go of every sound. The next list opens its sounds again. */
    fun clear() {
        for (sound in sounds.values) release(sound)
        sounds.clear()
    }

    private fun open(sound: Sound) {
        if (sound.src.isEmpty()) return
        val bundled = sound.bundled
        val src = if (bundled) sound.src.removePrefix("app:") else sound.src
        val player = MediaPlayer()
        sound.player = player
        if (PLAYER_REPORTS) reports?.watch(sound.node, sound.generation, sound.src, sound.flags) {
            sound.player?.takeIf { sound.prepared }?.currentPosition
        }
        player.setOnPreparedListener {
            if (sound.player === it) {
                sound.prepared = true
                if (PLAYER_REPORTS) reports?.loads(sound.node, it.duration)
                if (MEDIA_SEEK) move(sound)
                sync(sound)
            }
        }
        if (MEDIA_SEEK) player.setOnSeekCompleteListener {
            if (sound.player === it) {
                val moves = sound.seeking ?: return@setOnSeekCompleteListener
                moves.arrive()
                if (PLAYER_REPORTS) reports?.arrives(sound.node)
                if (moves.underWay) return@setOnSeekCompleteListener
                if (moves.waitToStart) {
                    moves.waitToStart = false
                    sync(sound)
                } else {
                    publish(sound, it)
                }
            }
        }
        if (PLAYER_REPORTS) player.setOnMediaTimeDiscontinuityListener { it, at ->
            if (sound.player === it && at.mediaClockRate > 0f) reports?.starts(sound.node)
        }
        player.setOnCompletionListener {
            if (sound.player === it) {
                if (MEDIA_SEEK && sound.seeking?.waitToStart == true) return@setOnCompletionListener
                sound.started = false
                sound.ended = true
                if (MEDIA_SEEK) sound.atEnd = true
                stories.releaseStory(it)
                if (PLAYER_REPORTS) reports?.ends(sound.node)
            }
        }
        player.setOnErrorListener { failed, what, extra ->
            if (sound.player === failed) fail(sound, "stopped what=$what extra=$extra")
            true
        }
        try {
            player.setAudioAttributes(
                AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_MEDIA)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                    .build(),
            )
            if (player.open(context, src, bundled, TYPES, address)) {
                player.prepareAsync()
            } else {
                fail(sound, "has a source that it may not open")
            }
        } catch (e: Exception) {
            fail(sound, "did not open ${e.javaClass.simpleName}")
        }
    }

    /** Brings the player to its row. `MediaPlayer` takes no setting while it prepares. */
    private fun sync(sound: Sound) {
        val player = sound.player?.takeIf { sound.prepared } ?: return
        try {
            val volume = if (sound.has(MUTED)) 0f else sound.volume
            player.setVolume(volume, volume)
            player.isLooping = sound.has(LOOP)
            if (!sound.audible || sound.ended || sound.has(COVERED)) stories.releaseStory(player)
            if (sound.stopped || !(onScreen || stories.owns(player)) || !take(sound, player)) {
                if (sound.started) player.pause()
                sound.started = false
            } else {
                if (!sound.started) {
                    if (MEDIA_SEEK && sound.atEnd) {
                        move(sound, restart = true)
                        return
                    }
                    if (MEDIA_SEEK && sound.seeking?.waitToStart == true) return
                    player.start()
                    if (MEDIA_SEEK) sound.played = true
                }
                sound.started = true
                // A player that is not playing would start when it gets a speed.
                if (sound.appliedRate != sound.rate) {
                    player.playbackParams = player.playbackParams.setSpeed(sound.rate)
                    sound.appliedRate = sound.rate
                }
                if (PLAYBACK_LEVEL) context.soundRuns()
            }
            publish(sound, player)
            if (PLAYER_REPORTS) reports?.follow(sound.node, sound.started, !sound.wanted)
        } catch (e: RuntimeException) {
            fail(sound, "refused ${e.javaClass.simpleName}")
        }
    }

    /** Android may refuse the service while the app leaves the screen. The sound then waits for the return. */
    private fun publish(sound: Sound, player: MediaPlayer) {
        try {
            stories.publish(context, player, sound.payload, sound.rate, sound.started)
        } catch (e: IllegalStateException) {
            Log.w("Exact", "audio node=${sound.node} has no service ${e.javaClass.simpleName}")
            stories.releaseStory(player)
            player.pause()
            sound.started = false
        }
    }

    /** Asks for the system controls and the audio focus, unless a player that plays has them. */
    private fun take(sound: Sound, player: MediaPlayer): Boolean {
        if (!BACKGROUND_PLAYBACK || !sound.audible || stories.playing) return true
        val claimed = stories.claim(context, player, pauses = false) { play ->
            sound.userPaused = !play
            sync(sound)
        }
        if (claimed) return true
        sound.userPaused = true
        if (PLAYER_REPORTS && !sound.started) reports?.refuses(sound.node)
        return false
    }

    /** Gives controls that no player uses to a sound that is heard. It then plays on off screen. */
    private fun lead() {
        if (stories.playing) return
        sounds.values.firstOrNull { it.started && it.audible }?.let(::sync)
    }

    /** System Pause and a loss of focus silence every sound. Play brings those sounds back. */
    private fun system(play: Boolean) {
        for (sound in sounds.values) if (if (play) sound.userPaused == true else sound.wanted) {
            sound.userPaused = if (play) null else true
            sync(sound)
        }
    }

    /** An address can hold a token, so the log only names the node. */
    private fun fail(sound: Sound, reason: String) {
        Log.w("Exact", "audio node=${sound.node} $reason")
        if (PLAYER_REPORTS) reports?.fails(sound.node)
        release(sound)
    }

    private fun release(sound: Sound) {
        if (PLAYER_REPORTS) reports?.drop(sound.node)
        stories.releaseStory(sound.player)
        sound.player?.release()
        sound.player = null
        sound.prepared = false
        sound.started = false
        sound.seeking = null
        sound.atEnd = false
        sound.played = false
        sound.appliedRate = 1f
    }

    internal companion object {
        const val AUDIO_TAIL_MAGIC = 0x45584155
        const val PAUSED = 1
        const val LOOP = 1 shl 1
        const val MUTED = 1 shl 2
        const val BUNDLED = 1 shl 4
        const val COVERED = 1 shl 6
        const val TYPES = ".mp3 .m4a .aac .wav .flac .ogg"
    }
}
