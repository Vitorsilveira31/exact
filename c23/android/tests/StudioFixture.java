package dev.exact.c23;

import android.view.View;
import android.widget.EditText;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.TimeUnit;
import org.json.JSONObject;
import org.robolectric.shadows.ShadowLooper;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class StudioFixture extends LoopbackFixture {
    private static final String OK = "{\"accepted\":true}";

    private Peer pending(String operation) throws Exception {
        Peer peer = receive(4740);
        String request = peer.out.toString("UTF-8");
        assertTrue(request, request.startsWith(operation + " HTTP/1.1\r\n"));
        String body = request.substring(request.indexOf("\r\n\r\n") + 4);
        if (operation.equals("POST /edit")) {
            assertTrue(request.contains("Content-Type: application/json\r\n"));
            assertTrue(request.contains("Content-Length: " + body.getBytes(StandardCharsets.UTF_8).length + "\r\n"));
            JSONObject edit = new JSONObject(body);
            assertEquals("note.ink", edit.getString("token"));
            assertEquals("#ff6600", edit.getString("value"));
        } else assertTrue(body.isEmpty());
        return peer;
    }

    private void board(boolean live, boolean current) throws Exception {
        String json = "{\"design\":\"original\",\"bounds\":{\"live\":1,\"refreshes\":2},\"cards\":["
                + "{\"name\":\"notes\",\"host\":\"web\",\"live\":" + live
                + ",\"current\":" + current + ",\"refreshing\":false,\"preview\":{\"design\":\"Night\","
                + "\"preview\":{\"url\":\"app:/notes\",\"seen\":["
                + "{\"texts\":{\"test_id\":\"title\",\"texts\":[\"Notes\",\"Today\"]}},"
                + "{\"style\":{\"test_id\":\"title\",\"property\":\"color\",\"value\":\"#123456\"}}]}}},"
                + "{\"name\":\"blue sky\",\"host\":\"linux\",\"live\":false,\"refreshing\":false,\"current\":true},"
                + "{\"name\":\"blocked\",\"host\":\"android\",\"live\":false,\"refreshing\":false,"
                + "\"current\":false,\"refused\":\"Busy\"}]}";
        pending("GET /board").reply(200, json);
        await(() -> Native.requestToken(0) == 0);
    }

    void exercise(View root, BlockingQueue<Reply> external) throws Exception {
        frames(2);
        board(false, true);
        assertEquals("notes", label(root, "name-notes"));
        assertEquals("not live", label(root, "live-notes"));
        assertEquals("current", label(root, "state-notes"));
        assertEquals("web", label(root, "host-notes"));
        assertEquals("app:/notes", label(root, "url-notes"));
        assertEquals("Night", label(root, "made-notes"));
        displayed(root, "Notes · Today");
        displayed(root, "color #123456");
        assertEquals("no preview", label(root, "state-blue sky"));
        assertEquals("Busy", label(root, "card-refused-blocked"));
        assertTrue(Native.timerDelay(0) < 0);
        View a = root.findViewWithTag("card-notes"), b = root.findViewWithTag("card-blue sky");
        resize((View)root.getParent(), 402, 740);
        assertEquals(a.getLeft(), b.getLeft());
        assertTrue(b.getTop() >= a.getBottom() + dp(root, 12));
        resize((View)root.getParent(), 940, 740);
        assertEquals(a.getTop(), b.getTop());
        assertEquals(a.getRight() + dp(root, 12), b.getLeft());

        tap(root, "select-blue sky");
        pending("POST /select/blue%20sky").reply(409, "{}");
        await(() -> Native.requestToken(1) == 0);
        assertEquals("select: HTTP 409 from http://127.0.0.1:4740", label(root, "refused-message"));
        board(false, true);
        assertEquals("select: HTTP 409 from http://127.0.0.1:4740", label(root, "refused-message"));
        assertTrue(calls.isEmpty());

        tap(root, "select-notes");
        pending("POST /select/notes").reply(200, OK);
        board(true, true);
        assertEquals("live", label(root, "live-notes"));
        assertNull(root.findViewWithTag("refused-message"));
        tap(root, "deselect-notes");
        pending("POST /deselect/notes").reply(200, OK);
        board(false, false);
        assertEquals("stale", label(root, "state-notes"));
        assertEquals(250, Native.timerDelay(0));
        int token = Native.timerToken(0);
        ShadowLooper.idleMainLooper(220, TimeUnit.MILLISECONDS);
        assertTrue(calls.isEmpty());
        ShadowLooper.idleMainLooper(30, TimeUnit.MILLISECONDS);
        board(false, false);
        assertNotEquals(token, Native.timerToken(0));
        ShadowLooper.idleMainLooper(250, TimeUnit.MILLISECONDS);
        board(false, true);
        assertTrue(Native.timerDelay(0) < 0);

        ((EditText)root.findViewWithTag("colour")).setText("#ff6600");
        tap(root, "edit");
        pending("POST /edit").reply(200, "{\"accepted\":false,\"refused\":"
                + "{\"code\":\"readonly\",\"message\":\"Locked\",\"fix\":\"Choose another token\"}}");
        board(false, true);
        assertEquals("Locked", label(root, "edit-refused-message"));
        assertEquals("Choose another token", label(root, "edit-refused-fix"));
        tap(root, "edit");
        pending("POST /edit").reply(200, OK);
        board(false, true);
        assertNull(root.findViewWithTag("edit-refused-message"));
        ShadowLooper.idleMainLooper(2000, TimeUnit.MILLISECONDS);
        assertTrue(calls.isEmpty());
        assertTrue(external.isEmpty());
    }
}
