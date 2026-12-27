package dev.exact.c23;

import android.view.MotionEvent;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.ListView;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class HistoryFixture {
    private static void layout(View root) { resize((View)root.getParent(), 620, 1060); }

    private static void edge(ListView rows, int direction) {
        // AbsListView clamps one scroll step to the viewport height.
        for (int step = 0; step < 400 && rows.canScrollList(direction); step++)
            rows.scrollListBy(direction * (rows.getHeight() - 1));
        assertEquals(direction < 0 ? 0 : rows.getCount() - 1,
                direction < 0 ? rows.getFirstVisiblePosition() : rows.getLastVisiblePosition());
    }

    static void exercise(View root) {
        layout(root);
        History page = root.findViewWithTag("transcript");
        assertTrue(page.getHeight() > dp(root, 125));
        assertNotNull(page.findViewWithTag("message-m-000000"));
        assertNotNull(page.findViewWithTag("message-m-000099"));
        assertTrue(label(root, "load-stats").startsWith("22960 UTF-8 body bytes"));
        tap(root, "history-1000");
        tap(root, "earlier");
        assertEquals("801–900 of 1000", label(root, "page-range"));
        assertNotNull(page.findViewWithTag("message-m-000800"));
        tap(root, "later");
        assertEquals("901–1000 of 1000", label(root, "page-range"));
        tap(root, "toggle-bounded");
        tap(root, "batch-32");
        tap(root, "step");
        layout(root);
        assertTrue(label(root, "load-stats").startsWith("48153 UTF-8 body bytes"));
        History transcript = root.findViewWithTag("transcript");
        assertNotSame(page, transcript);
        ListView rows = (ListView)transcript.getChildAt(0);
        assertEquals(200, rows.getCount());
        assertTrue(rows.getChildCount() > 0 && rows.getChildCount() < 40);
        assertEquals(199, rows.getLastVisiblePosition());
        View hit = rows.findViewWithTag("reply-hit-m-000999");
        assertNotNull(hit);
        tap(rows, "reply-m-000999");
        assertEquals("Replying to m-000999", label(root, "reply-target"));
        tap(root, "cancel-reply");
        assertTrue(hit.performLongClick());
        assertEquals("Replying to m-000999", label(root, "reply-target"));
        tap(root, "cancel-reply");
        touch(hit, MotionEvent.ACTION_DOWN, 10, 10);
        touch(hit, MotionEvent.ACTION_MOVE, 86, 11);
        touch(hit, MotionEvent.ACTION_UP, 86, 11);
        assertEquals("Replying to m-000999", label(root, "reply-target"));
        tap(root, "cancel-reply");

        layout(root);
        edge(rows, -1);
        frames(4);
        layout(root);
        assertEquals("700–899 · resident window, not whole history", label(root, "window-range"));
        assertNotNull(rows.findViewWithTag("message-m-000800"));
        edge(rows, 1);
        frames(4);
        layout(root);
        assertEquals("799–998 · resident window, not whole history", label(root, "window-range"));
        tap(root, "latest");
        EditText field = root.findViewWithTag("stress-input");
        field.setText("Oi 🎉");
        field.onEditorAction(EditorInfo.IME_ACTION_DONE);
        layout(root);
        assertEquals(201, rows.getCount());
        assertNotNull(rows.findViewWithTag("message-local-echo"));
        tap(root, "reset");
        String text = "é".repeat(512);
        field.setText(text);
        assertEquals(text, label(root, "stress-echo"));
        field.setText(text + "a");
        assertNotNull(root.findViewWithTag("draft-error"));
        assertEquals(text, label(root, "stress-echo"));
        field.setText("");
        tap(root, "history-10000");
        tap(root, "toggle-windowed");
        layout(root);
        assertEquals(10000, rows.getCount());
        tap(root, "start");
        frames(38);
        tap(root, "pause");
        assertFalse(label(root, "stats").contains("revision 0/120"));
        assertTrue(rows.getChildCount() < 40);
        tap(root, "history-100000");
        layout(root);
        assertEquals(200, rows.getCount());
        assertEquals(199, rows.getLastVisiblePosition());
        tap(root, "reset");
        tap(root, "toggle-eager");
        layout(root);
        assertNotNull(page.findViewWithTag("message-m-000099"));
    }
}
