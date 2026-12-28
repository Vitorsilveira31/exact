package dev.exact.c23;

import android.view.KeyEvent;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// Replay host/linux/tests/desktop/editor.rs through the Android text control.
@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35)
public final class EditorFixture {
    @Test public void commitBeforeBlurAndOncePerReturn() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            View root = activity.get().findViewById(android.R.id.content);
            EditText editor = root.findViewWithTag("editor");
            View refocus = displayed(root, "Refocus");
            assertEquals("Log ()", label(root, "trace"));
            assertTrue(refocus.performClick());
            assertTrue(editor.isFocused());
            assertTrue(refocus.performClick());
            assertEquals("Log in ()", label(root, "trace"));
            editor.setText("a");
            assertEquals("Log in (a)", label(root, "trace"));
            assertTrue(editor.isFocused());
            if ("editor-multiline".equals(System.getProperty("contract"))) {
                editor.setSelection(1);
                editor.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_ENTER));
                editor.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_ENTER));
                assertEquals("a\n", editor.getText().toString());
                assertEquals("Log in (a\n)", label(root, "trace"));
                editor.append("b");
                tap(root, "dismiss");
                assertFalse(editor.isFocused());
                assertEquals("Log in commit[a\nb] out[a\nb] (a\nb)", label(root, "trace"));
                return;
            }
            tap(root, "dismiss");
            assertFalse(editor.isFocused());
            tap(root, "dismiss");
            assertEquals("Log in commit[a] out[a] (a)", label(root, "trace"));

            assertTrue(refocus.performClick());
            editor.setText("ab");
            assertEquals("Log in commit[a] out[a] in (ab)", label(root, "trace"));
            editor.setText("a");
            tap(root, "dismiss");
            String trace = "Log in commit[a] out[a] in out[a] ";
            assertEquals(trace + "(a)", label(root, "trace"));

            // Return settles the edit even if the keyboard leaves focus here.
            assertTrue(refocus.performClick());
            editor.setText("abc");
            editor.onEditorAction(EditorInfo.IME_ACTION_DONE);
            assertEquals(trace + "in commit[abc] (abc)", label(root, "trace"));
            editor.onEditorAction(EditorInfo.IME_ACTION_DONE);
            tap(root, "dismiss");
            assertEquals(trace + "in commit[abc] out[abc] (abc)", label(root, "trace"));
        } finally {
            activity.pause().stop().destroy();
        }
    }
}
