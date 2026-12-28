package android.util;

/** Replaces the class of android.jar, whose methods only throw. */
public final class Log {
    public static int w(String tag, String message) {
        System.out.println(tag + ": " + message);
        return 0;
    }

    public static int e(String tag, String message, Throwable cause) {
        return w(tag, message + " " + cause);
    }

    public static int i(String tag, String message) {
        return w(tag, message);
    }
}
