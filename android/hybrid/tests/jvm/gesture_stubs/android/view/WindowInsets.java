package android.view;

import android.graphics.Insets;

/** The insets of a window that shows only the software keyboard. */
public final class WindowInsets {
    private final Insets keyboard;

    public WindowInsets(Insets keyboard) { this.keyboard = keyboard; }

    public Insets getInsets(int types) { return keyboard; }

    public static final class Type {
        public static int ime() { return 8; }
    }
}
