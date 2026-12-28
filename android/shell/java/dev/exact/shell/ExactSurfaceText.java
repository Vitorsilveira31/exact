package dev.exact.shell;

/** A surface editor can outlive the native handle of its canvas. */
public final class ExactSurfaceText {
    private ExactSurfaceText() {}

    private static native boolean nativeText(long handle, String text, int from, int to);
    private static native boolean nativeDelete(long handle, int before, int after, boolean codePoints);

    public static boolean text(ExactAppSurface surface, String text, int from, int to) {
        synchronized (surface.handleLock) {
            return surface.handle != 0 && nativeText(surface.handle, text, from, to);
        }
    }

    public static boolean delete(ExactAppSurface surface, int before, int after, boolean codePoints) {
        synchronized (surface.handleLock) {
            return surface.handle != 0 && before >= 0 && after >= 0
                    && nativeDelete(surface.handle, before, after, codePoints);
        }
    }
}
