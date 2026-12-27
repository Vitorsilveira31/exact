package dev.exact.c23;

import android.view.View;
import android.widget.EditText;
import android.widget.TextView;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.concurrent.BlockingQueue;
import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.LoopbackFixture.await;
import static org.junit.Assert.*;

final class NotesFixture {
    private static String data(String file) throws Exception {
        return Files.readString(Path.of("../apps/notes/data", file + ".json"));
    }

    private static Reply read(BlockingQueue<Reply> requests, String path) throws Exception {
        Reply reply = next(requests, "notes.example");
        assertEquals("GET", reply.getRequestMethod());
        assertEquals(path, reply.getURL().getFile());
        assertEquals(0, reply.sent.size());
        return reply;
    }

    private static Reply save(BlockingQueue<Reply> requests, String id, String value) throws Exception {
        Reply reply = next(requests, "notes.example");
        assertEquals("PATCH", reply.getRequestMethod());
        assertEquals("/notes/" + id, reply.getURL().getFile());
        assertEquals("application/json", reply.getRequestProperty("Content-Type"));
        assertEquals("{\"id\":\"" + id + "\",\"title\":\"" + value + "\"}", reply.sent.toString("UTF-8"));
        return reply;
    }

    private static void go(Main main, String path) {
        assertEquals(1, Native.go(path.getBytes(StandardCharsets.UTF_8)));
        main.refreshRows();
    }

    static void exercise(Main main, View root, BlockingQueue<Reply> requests) throws Exception {
        byte[] json = "{}".getBytes(StandardCharsets.UTF_8);
        assertNull(main.download("https://notes.example/notes", "PATCH", json));
        assertNull(main.download("https://notes.example/notes/1?redirect", "PATCH", json));
        assertNull(main.download("https://other.example/notes/1", "PATCH", json));

        read(requests, "/notes").reply(503, "{}");
        awaitTag(root, "retry-list");
        go(main, "/notes/1");
        read(requests, "/notes/1").reply(500, "{}");
        awaitTag(root, "retry-detail");
        EditText input = root.findViewWithTag("title");
        assertEquals("Title", input.getContentDescription());
        input.setText("Remember this");
        tap(root, "retry-detail");
        assertNotNull(root.findViewWithTag("retry-list"));
        assertNull(root.findViewWithTag("retry-detail"));
        Reply detail = read(requests, "/notes/1");
        tap(root, "retry-list");
        assertNull(root.findViewWithTag("retry-list"));
        read(requests, "/notes").reply(200, data("notes").replace("\"id\": 1", "\"pinned\": true, \"id\": 1"));
        detail.reply(200, data("note-1"));
        await(() -> Native.requestToken(0) == 0 && Native.requestToken(1) == 0);
        assertEquals("Remember this", label(root, "title"));
        main.onBackPressed();
        resize((View)root.getParent(), 392, 812);
        TextView label = root.findViewWithTag("title-1");
        assertEquals("Groceries", label.getText());
        assertTrue(label.getWidth() > 0 && label.getHeight() > 0);
        assertEquals(0xff1d4ed8, label.getCurrentTextColor());
        assertNotNull(root.findViewWithTag("pinned-1"));
        assertNull(root.findViewWithTag("pinned-2"));

        tap(root, "row-2");
        Reply stale = read(requests, "/notes/2");
        assertEquals("", label(root, "title"));
        tap(root, "save");
        assertEquals(0, Native.requestToken(2));
        main.onBackPressed();
        assertEquals(0, Native.requestToken(1));
        stale.reply(200, data("note-2"));
        tap(root, "row-2");
        assertEquals("", label(root, "title"));
        read(requests, "/notes/2").reply(200, data("note-2"));
        await(() -> Native.requestToken(1) == 0);
        assertEquals("Ideas", label(root, "title"));
        input.setText("Ideas, sorted");
        tap(root, "save");
        save(requests, "2", "Ideas, sorted").reply(500, "{}");
        awaitTag(root, "error");
        read(requests, "/notes").reply(200, data("notes"));
        await(() -> Native.requestToken(0) == 0);
        assertNotNull(root.findViewWithTag("error"));
        tap(root, "save");
        save(requests, "2", "Ideas, sorted").reply(200, data("note-2-saved"));
        await(() -> Native.requestToken(2) == 0);
        read(requests, "/notes").reply(200, data("notes-saved"));
        await(() -> Native.requestToken(0) == 0);
        assertNull(root.findViewWithTag("error"));
        main.onBackPressed();
        assertEquals("Ideas, sorted", label(root, "title-2"));

        tap(root, "row-1");
        Reply loading = read(requests, "/notes/1");
        input.setText("New title");
        input.setText("");
        tap(root, "save");
        save(requests, "1", "").reply(500, "{}");
        loading.reply(200, data("note-1"));
        awaitTag(root, "error");
        read(requests, "/notes").reply(200, data("notes-saved"));
        await(() -> Native.requestToken(0) == 0 && Native.requestToken(1) == 0);
        assertEquals("", label(root, "title"));
        go(main, "/unknown");
        tap(root, "not-found-home");
        assertEquals("/", Native.decode(Native.location()));
        assertTrue(requests.isEmpty());
    }
}
