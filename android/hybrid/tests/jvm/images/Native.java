package exact.android;

/** Prints what the host hands to the engine. */
public final class Native {
    public static boolean hasPendingRevision(long handle) {
        return false;
    }

    public static boolean nativeEvent(
            long handle, long revision, int node, int generation, int kind, String value, long nowMs) {
        System.out.println("event " + handle + " " + revision + " " + node + " " + generation + " " + kind
                + " [" + value + "] " + nowMs);
        return true;
    }
}
