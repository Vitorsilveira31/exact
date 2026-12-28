package exact.android

import android.content.Context
import android.media.AudioAttributes
import android.media.AudioFocusRequest
import android.media.AudioManager
import android.os.Bundle
import android.os.Handler
import android.os.HandlerThread
import android.os.SystemClock
import android.util.Log
import java.io.IOException
import java.util.concurrent.atomic.AtomicInteger

internal const val SOUND_COMMANDS = true

/** Plays the sounds of one window (LLP 1096 D9). */
open class SoundActivity : MotionActivity() {
    internal lateinit var sounds: SoundPlayer

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        sounds = SoundPlayer(this)
    }

    override fun onStart() {
        super.onStart()
        sounds.visible = true
    }

    override fun onStop() {
        sounds.hide()
        super.onStop()
    }

    override fun onDestroy() {
        sounds.close()
        super.onDestroy()
    }
}

/** The owner's turn empties the engine's queue even while nothing can sound. */
internal fun ExactActivity.drainSounds(handle: Long) = sounds.drain(handle)

internal class SoundPlayer(private val context: Context) {
    @Volatile var visible = false
    /** How often every voice was dropped. Operations taken before the last time do not play. */
    private val ends = AtomicInteger()

    // These belong to the owner.
    private var told = 0
    private var files: Array<String>? = null

    // The rest belongs to this thread.
    private val thread = HandlerThread("ExactSound").apply { start() }
    private val handler = Handler(thread.looper)
    private var output = 0L
    private var open = false
    private var quietSince = 0L
    private val audio = context.getSystemService(AudioManager::class.java)
    private var focus: AudioFocusRequest? = null
    /** Another app has the focus for a moment, and Android will say when it is back. */
    private var waiting = false
    private val tick = Runnable { watch() }

    /** Runs on the owner. */
    fun drain(handle: Long) {
        val end = ends.get()
        val operations = SoundNative.take(handle, if (visible) System.nanoTime() else 0L, end != told)
        told = end
        if (operations == null) return
        val files = files ?: SoundNative.files(handle).also { files = it }
        handler.post { if (end == ends.get()) play(files, operations) }
    }

    /** Ends every voice until the app is in front again. */
    fun hide() {
        visible = false
        ends.incrementAndGet()
        handler.postAtFrontOfQueue { waiting = false; halt() }
    }

    fun close() {
        hide()
        handler.post {
            if (output != 0L) SoundOutput.close(output)
            output = 0L
        }
        thread.quitSafely()
    }

    private fun play(files: Array<String>, operations: ByteArray) {
        // A record starts with its kind. Only a hit needs a stream.
        if ((operations.indices step RECORD).any { operations[it] == PLAY || operations[it] == LOOP }) {
            quietSince = 0L
            if (SOUND_SESSION == "playback" && !holdFocus()) return end("another app has the audio focus")
            if (!open) {
                if (output == 0L) output = load(files)
                try {
                    SoundOutput.start(output, USAGE)
                } catch (error: IllegalStateException) {
                    return end(error.message)
                }
                open = true
                handler.postDelayed(tick, WATCH_MS)
            }
        }
        if (open && !SoundOutput.send(output, operations)) Log.w("Exact", "Sound dropped: too many at once")
    }

    private fun load(files: Array<String>) = SoundOutput.open(Array(files.size) { index ->
        try {
            context.assets.open("app_assets/${files[index].removePrefix("assets/")}").use { it.readBytes() }
        } catch (error: IOException) {
            Log.w("Exact", "Sound not loaded: ${files[index]}", error)
            ByteArray(0)
        }
    })

    private fun watch() {
        val dropped = SoundOutput.dropped(output)
        if (dropped > 0) Log.w("Exact", "Sound dropped: $dropped came too late")
        // The device changes when headphones connect, for example.
        if (SoundOutput.failed(output)) return end("the audio device changed")
        val now = SystemClock.uptimeMillis()
        if (SoundOutput.busy(output)) {
            quietSince = 0L
        } else {
            releaseFocus()
            if (quietSince == 0L) quietSince = now
            if (now - quietSince >= QUIET_MS) return halt()
        }
        handler.postDelayed(tick, WATCH_MS)
    }

    /** Drops every voice. The engine hears of it with the next turn, and a later hit starts again. */
    private fun end(why: String?) {
        Log.w("Exact", "Sounds ended: $why")
        ends.incrementAndGet()
        halt()
    }

    private fun halt() {
        handler.removeCallbacks(tick)
        if (open) SoundOutput.stop(output)
        open = false
        if (!waiting) releaseFocus()
    }

    private fun holdFocus(): Boolean {
        if (focus != null) return !waiting
        // The app's own audio plays on under a sound.
        val gain = if (BACKGROUND_AUDIO) AudioManager.AUDIOFOCUS_GAIN_TRANSIENT_MAY_DUCK
        else AudioManager.AUDIOFOCUS_GAIN_TRANSIENT
        val request = AudioFocusRequest.Builder(gain)
            .setAudioAttributes(AudioAttributes.Builder().setUsage(USAGE)
                .setContentType(AudioAttributes.CONTENT_TYPE_SONIFICATION).build())
            .setOnAudioFocusChangeListener(::focusChanged, handler)
            .build()
        if (audio.requestAudioFocus(request) != AudioManager.AUDIOFOCUS_REQUEST_GRANTED) return false
        focus = request
        return true
    }

    private fun focusChanged(change: Int) {
        // Android lowers the volume by itself for a short sound of another app.
        if (focus == null || change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK) return
        waiting = change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT
        if (change < 0) end("another app took the audio focus") else if (!open) releaseFocus()
    }

    private fun releaseFocus() {
        focus?.let(audio::abandonAudioFocusRequest)
        focus = null
    }
}

private val USAGE = if (SOUND_SESSION == "ambient") AudioAttributes.USAGE_ASSISTANCE_SONIFICATION
else AudioAttributes.USAGE_MEDIA
/** The bytes and the kinds of `android/sound/src/mixer.rs`. */
private const val RECORD = 56
private const val PLAY: Byte = 1
private const val LOOP: Byte = 4
private const val WATCH_MS = 250L
private const val QUIET_MS = 5_000L
