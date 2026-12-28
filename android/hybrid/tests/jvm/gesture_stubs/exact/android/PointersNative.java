package exact.android;

/** Keeps the last report instead of calling the library. */
public final class PointersNative {
    static int sent = -1;

    public static boolean set(long handle, int kinds, long nowMs) {
        boolean changed = kinds != sent;
        sent = kinds;
        return changed;
    }
}
