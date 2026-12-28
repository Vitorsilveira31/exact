package exact.android;

/** Keeps the last radius instead of calling the library. */
public final class CornerNative {
    static float sent;

    public static void set(long handle, float radius, long nowMs) { sent = radius; }
}
