package dev.exact.c23;

import android.view.View;
import android.widget.EditText;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.TimeUnit;
import org.robolectric.shadows.ShadowLooper;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// The first reply stays open during the debounced edit, following
// host/linux/trials/gtk/desktop_test.py's two-page connected trial.
final class PagedFixture {
    private static String page(int first) {
        StringBuilder data = new StringBuilder("{\"last\":" + (first == 30) + ",\"rows\":[");
        for (int n = first; n < first + 30; n++) {
            if (n != first) data.append(',');
            data.append("{\"id\":\"").append(n).append("\",\"title\":\"Tile ").append(n).append("\"}");
        }
        return data.append("]}").toString();
    }

    private static void state(View root, String text) throws Exception {
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);
        do {
            ShadowLooper.idleMainLooper();
            if (text.equals(label(root, "state"))) {
                // Wait for the actual window traversal. A provisional
                // measure can still have the old viewport after IME edits.
                frames(2);
                return;
            }
            Thread.sleep(5);
        } while (System.nanoTime() < end);
        assertEquals(text, label(root, "state"));
    }

    private static boolean seeking() {
        for (int i = 0; i < Native.requestCount(); i++) {
            if (Native.requestToken(i) > 0 && Native.decode(Native.requestUrl(i)).contains("/search/")) return true;
        }
        return false;
    }

    static void exercise(View root, BlockingQueue<Reply> requests) throws Exception {
        frames(2);
        Reply first = next(requests, "list.example");
        assertEquals("/rows/1", first.getURL().getPath());
        assertEquals("0|2|false|0", label(root, "state"));
        EditText search = root.findViewWithTag("search");
        assertEquals("Search", search.getContentDescription());
        int token = Native.timerToken(0);
        for (String draft : new String[]{"b", "bl", "blu", "blue"}) {
            search.setText(draft);
            assertNotEquals(token, Native.timerToken(0));
            token = Native.timerToken(0);
            assertEquals(300, Native.timerDelay(0));
            ShadowLooper.idleMainLooper(100, TimeUnit.MILLISECONDS);
            assertFalse(seeking());
        }
        ShadowLooper.idleMainLooper(199, TimeUnit.MILLISECONDS);
        assertFalse(seeking());
        assertTrue(requests.isEmpty());
        ShadowLooper.idleMainLooper(1, TimeUnit.MILLISECONDS);
        Reply found = next(requests, "list.example");
        assertEquals("/search/blue", found.getURL().getPath());
        found.reply(200, "{\"rows\":[]}");
        search.setText("later");
        ShadowLooper.idleMainLooper(200, TimeUnit.MILLISECONDS);
        tap(root, "close-search");
        assertNull(root.findViewWithTag("search"));
        assertTrue(Native.timerDelay(0) < 0);
        ShadowLooper.idleMainLooper(500, TimeUnit.MILLISECONDS);
        assertTrue(requests.isEmpty());
        first.reply(200, page(0));
        state(root, "30|2|false|0");
        Lists list = root.findViewWithTag("rows");
        assertEquals("Tile 0", label(root, "row-0"));
        assertEquals(dp(root, 44), root.findViewWithTag("row-0").getHeight());
        assertEquals(dp(root, 16), root.findViewWithTag("row-0").getPaddingLeft());
        assertEquals(dp(root, 16), root.findViewWithTag("row-0").getPaddingRight());
        assertNull(root.findViewWithTag("row-29"));
        int port = list.port.getHeight();
        assertTrue(port > dp(root, 200) && port < dp(root, 480));
        int pitch = dp(root, 44);
        int atEdge = (2 * port + pitch - 1) / pitch;
        assertEquals(atEdge, list.rows.getChildCount());
        int edge = dp(root, 29 * 44) - port * 3 / 2;
        list.port.scrollTo(0, edge - 1);
        assertEquals(edge - 1, list.port.getScrollY());
        frames(2);
        assertEquals("30|2|false|0", label(root, "state"));
        assertTrue(requests.isEmpty());
        list.port.scrollTo(0, edge + 1);
        assertEquals(edge + 1, list.port.getScrollY());
        frames(2);
        assertEquals("scroll=" + list.port.getScrollY() + " span=" + list.port.getHeight()
                + " edge=" + edge + " expected span=" + port + " content=" + list.rows.getHeight(),
                "30|2|false|1", label(root, "state"));
        assertTrue(Native.requestToken(1) > 0);
        Reply second = next(requests, "list.example");
        assertEquals("/rows/2", second.getURL().getPath());
        list.port.scrollTo(0, edge + 50);
        frames(2);
        assertEquals("30|2|false|1", label(root, "state"));
        assertTrue(requests.isEmpty());
        second.reply(200, page(30));
        state(root, "60|3|true|1");
        int bottom = list.rows.getHeight() - list.port.getHeight();
        boolean jump = bottom - list.port.getScrollY() > 3 * port;
        list.port.scrollTo(0, bottom);
        frames(2);
        state(root, "60|3|true|2");
        assertEquals("Tile 59", label(root, "row-59"));
        assertNull(root.findViewWithTag("row-0"));
        int expected = jump ? (int)Math.ceil(1.25 * port / pitch) : atEdge;
        assertEquals(expected, list.rows.getChildCount());
        ShadowLooper.idleMainLooper(5000, TimeUnit.MILLISECONDS);
        assertEquals("60|3|true|2", label(root, "state"));
        assertTrue(requests.isEmpty());
    }
}
