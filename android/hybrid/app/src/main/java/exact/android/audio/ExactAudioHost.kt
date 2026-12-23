package exact.android

import android.content.Context
import android.media.AudioAttributes
import android.media.MediaPlayer
import android.util.Log
import java.nio.ByteBuffer

internal const val EXACT_AUDIO = true

/** Holds the sounds of the scene, so an activity without an `audio` has no field for them. */
open class AudioActivity : HapticActivity() {
    private var audio: ExactAudioHost? = null

    internal fun bindAudio(address: (String) -> String) {
        audio = ExactAudioHost(this, address)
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

/**
 * Plays the scene's `audio` elements. They draw nothing, so each is a `MediaPlayer` that lives as
 * long as its node keeps the same source. A sound plays while the page and the dialog that hold it
 * and the app are on screen, and then goes on from where it stopped.
 */
internal class ExactAudioHost(private val context: Context, private val address: (String) -> String) {
    private class Sound(val node: Int, val generation: Int, val src: String) {
        var player: MediaPlayer? = null
        var prepared = false
        var started = false
        var ended = false
        var flags = PAUSED
        var volume = 1f
        var rate = 1f
        var appliedRate = 1f

        fun has(flag: Int): Boolean = flags and flag != 0
    }

    private val sounds = HashMap<Int, Sound>(4)
    private var onScreen = false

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
            check(end - buf.position() >= 24) { "truncated EXAU row" }
            val node = buf.int
            val generation = buf.int
            val flags = buf.int
            val volume = buf.float
            val rate = buf.float
            val length = buf.int
            check(length in 0..end - buf.position()) { "invalid EXAU src length $length" }
            val src = String(ByteArray(length).also(buf::get), Charsets.UTF_8)
            val old = sounds[node]
            val sound = if (old?.generation == generation && old.src == src) old else Sound(node, generation, src)
            // Playing again starts a sound that ended over, and opens one that failed.
            val plays = sound.has(PAUSED) && flags and PAUSED == 0
            if (plays) sound.ended = false
            sound.flags = flags
            sound.volume = volume
            sound.rate = rate
            if (sound !== old) {
                old?.let(::release)
                sounds[node] = sound
                open(sound)
            } else if (plays && sound.player == null) {
                open(sound)
            }
            sync(sound)
            gone.remove(node)
        }
        for (node in gone) sounds.remove(node)?.let(::release)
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
        // Only an `audio` plays a bundled file by its `app:` address.
        val bundled = sound.has(BUNDLED) || sound.src.startsWith("app:/assets/")
        val src = if (bundled) sound.src.removePrefix("app:") else sound.src
        val player = MediaPlayer()
        sound.player = player
        player.setOnPreparedListener {
            if (sound.player === it) {
                sound.prepared = true
                sync(sound)
            }
        }
        player.setOnCompletionListener {
            if (sound.player === it) {
                sound.started = false
                sound.ended = true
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
            if (!onScreen || sound.ended || sound.has(PAUSED or COVERED)) {
                if (sound.started) player.pause()
                sound.started = false
                return
            }
            if (!sound.started) player.start()
            sound.started = true
            // A player that is not playing would start when it gets a speed.
            if (sound.appliedRate != sound.rate) {
                player.playbackParams = player.playbackParams.setSpeed(sound.rate)
                sound.appliedRate = sound.rate
            }
        } catch (e: RuntimeException) {
            fail(sound, "refused ${e.javaClass.simpleName}")
        }
    }

    /** An address can hold a token, so the log only names the node. */
    private fun fail(sound: Sound, reason: String) {
        Log.w("Exact", "audio node=${sound.node} $reason")
        release(sound)
    }

    private fun release(sound: Sound) {
        sound.player?.release()
        sound.player = null
        sound.prepared = false
        sound.started = false
        sound.appliedRate = 1f
    }

    private companion object {
        const val AUDIO_TAIL_MAGIC = 0x45584155
        const val PAUSED = 1
        const val LOOP = 1 shl 1
        const val MUTED = 1 shl 2
        const val BUNDLED = 1 shl 4
        const val COVERED = 1 shl 6
        val TYPES = arrayOf(".mp3", ".m4a", ".aac", ".wav", ".flac", ".ogg")
    }
}
