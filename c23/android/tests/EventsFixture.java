package dev.exact.c23;

import android.view.KeyEvent;
import android.view.View;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.ScrollView;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// The original web-fixture/events Contract, including the asynchronous rows request.
@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35, qualifiers = "mdpi")
public final class EventsFixture {
    private static EditText focus(View root, String tag) {
        EditText field = root.findViewWithTag(tag);
        assertTrue(tag, field.requestFocus());
        assertTrue(tag, field.isFocused());
        return field;
    }

    @Test public void fieldEventsAndScroll() throws Exception {
        var activity = Robolectric.buildActivity(Main.class);
        var requests = new LinkedBlockingQueue<Reply>();
        activity.get().connections = url -> new Reply(url, requests);
        activity.setup();
        try {
            View root = activity.get().findViewById(android.R.id.content);
            Reply rows = requests.poll(5, TimeUnit.SECONDS);
            assertNotNull(rows);
            assertEquals("https://events.example/rows", rows.getURL().toString());
            rows.reply(200, "[{\"id\":\"a\",\"title\":\"Row\"}]");
            for (int i = 0; i < 100 && !"1".equals(label(root, "rows")); ++i) {
                Thread.sleep(10);
                frames(1);
            }
            assertEquals("1", label(root, "rows"));
            assertTrue(root.findViewWithTag("press").performClick());
            focus(root, "input").setText("Olá");
            focus(root, "focus");
            focus(root, "focus");
            focus(root, "blur");
            assertEquals("1|Olá|1|0|||||0|0|", label(root, "state"));
            focus(root, "focusin");
            focus(root, "focusout");
            EditText field = focus(root, "change");
            field.setText("novo");
            assertEquals("1|Olá|1|1|||||1|1|", label(root, "state"));
            // The Rust Android host does not send Contract keyboard events from text inputs.
            for (String key : new String[]{"key", "keyup", "keycapture"}) {
                EditText target = focus(root, key);
                target.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_A));
                target.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, KeyEvent.KEYCODE_A));
            }
            String expected = "1|Olá|1|1||||novo|1|1|";
            assertEquals(expected, label(root, "state"));
            assertEquals("novo", field.getText().toString());
            ScrollView scroll = root.findViewWithTag("scroll");
            HorizontalScrollView across = (HorizontalScrollView) scroll.getChildAt(0);
            across.scrollTo(dp(root, 12), 0);
            scroll.scrollTo(0, dp(root, 48));
            assertEquals(expected + ";12,0;12,48", label(root, "state"));
        } finally {
            activity.pause().stop().destroy();
        }
    }
}
