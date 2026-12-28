package exact.android;

/** Replaces the native methods of the update library. */
public final class DeliveryRefusals {
    static String reported = "";
    static Error failure;

    public static byte[] refused(long handle) {
        if (failure != null) throw failure;
        return " 0".getBytes();
    }

    public static void report(long handle, String reason) {
        reported += handle + " " + reason + ";";
    }
}
