package android.view;

import android.graphics.Insets;

/** The insets of a window with only the software keyboard, or only a status bar. */
public final class WindowInsets {
    private final Insets insets;
    /** From the top left clockwise. Null where the window has no such corner. */
    public final RoundedCorner[] cornersForTest = new RoundedCorner[4];

    public WindowInsets(Insets insets) { this.insets = insets; }

    public Insets getInsets(int types) { return insets; }

    public boolean isVisible(int types) { return false; }

    public RoundedCorner getRoundedCorner(int position) { return cornersForTest[position]; }

    public static final class Type {
        public static int systemBars() { return 7; }
        public static int navigationBars() { return 2; }
        public static int ime() { return 8; }
        public static int displayCutout() { return 128; }
    }
}
