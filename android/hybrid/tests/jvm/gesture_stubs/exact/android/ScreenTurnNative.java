package exact.android;

/** Keeps the last turn instead of calling the library. */
public final class ScreenTurnNative {
    static int sent;

    public static void set(long handle, int turn) { sent = turn; }
}
