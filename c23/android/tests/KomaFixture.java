package dev.exact.c23;

import android.view.KeyEvent;
import android.view.View;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.Consumer;
import org.robolectric.android.controller.ActivityController;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class KomaFixture {
    private static KeyEvent shortcut(int modifiers) {
        return new KeyEvent(0, 0, KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_SYSRQ, 0, modifiers);
    }

    static void exercise(ActivityController<Main> activity, View root) {
        Main main = activity.get();
        View button = displayed(root, "Capture all displays");
        View content = main.findViewById(android.R.id.content);
        AtomicReference<Consumer<Boolean>> result = new AtomicReference<>();
        main.koma.copy = (window, rect, callback) -> {
            assertSame(main.getWindow(), window);
            assertEquals(content.getWidth(), rect.width());
            assertEquals(content.getHeight(), rect.height());
            assertNull(result.getAndSet(callback));
        };
        int modifiers = KeyEvent.META_CTRL_ON | KeyEvent.META_SHIFT_ON;
        assertNotNull(root.findViewWithTag("ready"));
        assertTrue(button.isEnabled());
        activity.windowFocusChanged(false);
        assertFalse(main.koma.shortcut(shortcut(modifiers)));
        activity.windowFocusChanged(true);
        resize(content, 402, 920);
        assertFalse(main.koma.shortcut(shortcut(KeyEvent.META_CTRL_ON)));
        assertNull(result.get());
        boolean fail = Boolean.getBoolean("koma.button");
        if (fail) assertTrue(button.performClick());
        else assertTrue(main.dispatchKeyEvent(shortcut(modifiers)));
        assertEquals("Capturing", label(root, "status"));
        assertFalse(button.isEnabled());
        assertNotNull(result.get());
        button.performClick();
        main.dispatchKeyEvent(shortcut(modifiers));
        result.get().accept(!fail);
        String summary = fail ? "Capture failed. Restart Koma to retry."
                : "App window: " + content.getWidth() + " × " + content.getHeight() + " px, "
                + content.getResources().getDisplayMetrics().densityDpi + " DPI.";
        assertEquals(summary, label(root, "status"));
        result.get().accept(fail);
        assertEquals(summary, label(root, "status"));
        assertEquals(0, Native.serviceToken(0));
    }
}
