package exact.android;

/** Replaces the native methods of the update library, which lists {@link #missing} for any metadata. */
public final class DeliveryNative {
    static String missing;
    static boolean activated;

    public static byte[] stage(long handle, byte[] metadata) {
        return missing.getBytes();
    }

    public static void blob(long handle, String digest, String file) {}

    public static void activate(long handle) {
        activated = true;
    }

    public static byte[] status(long handle) {
        return "{}".getBytes();
    }
}
