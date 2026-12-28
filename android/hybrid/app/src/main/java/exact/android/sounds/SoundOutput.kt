package exact.android

internal object SoundNative {
    /**
     * The operations of the last turns. [now] is `System.nanoTime()`, or 0 while nothing can sound.
     * [ended] says that the player dropped its voices since the last call.
     */
    @JvmStatic external fun take(handle: Long, now: Long, ended: Boolean): ByteArray?
    @JvmStatic external fun files(handle: Long): Array<String>
}

/** The mixer and its AAudio stream (`android/sound`). One thread calls it. */
internal object SoundOutput {
    init { System.loadLibrary("exact_sound") }

    @JvmStatic external fun open(files: Array<ByteArray>): Long
    /** Opens the stream. Throws [IllegalStateException] if Android has none. */
    @JvmStatic external fun start(output: Long, usage: Int)
    @JvmStatic external fun send(output: Long, operations: ByteArray): Boolean
    @JvmStatic external fun busy(output: Long): Boolean
    @JvmStatic external fun failed(output: Long): Boolean
    @JvmStatic external fun dropped(output: Long): Int
    /** Closes the stream and drops every voice. */
    @JvmStatic external fun stop(output: Long)
    @JvmStatic external fun close(output: Long)
}
