package dev.exact.c23;

import android.app.Activity;
import android.content.ClipboardManager;
import android.content.Intent;
import android.view.KeyEvent;
import android.view.View;
import android.widget.EditText;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.BlockingQueue;
import org.json.JSONObject;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class LocalChatFixture extends LoopbackFixture {
    private static final String MODELS = "{\"models\":[{\"name\":\"sample\",\"size\":3300000000}]}";
    private static final String GREEN =
            "{\"message\":{\"role\":\"assistant\",\"content\":\"Green.\"},\"done\":true}";

    private Peer called(String op) throws Exception {
        Peer peer = receive(11434);
        assertEquals(60000, peer.timeout);
        String request = peer.out.toString("UTF-8");
        assertTrue(request.startsWith(op + " HTTP/1.1\r\n"));
        if (op.startsWith("POST ")) assertTrue(request.contains("Content-Type: application/json\r\n"));
        else assertTrue(request.endsWith("\r\n\r\n"));
        return peer;
    }

    private static JSONObject body(Peer peer) throws Exception {
        String request = peer.out.toString("UTF-8");
        return new JSONObject(request.substring(request.indexOf("\r\n\r\n")+4));
    }

    // Break the response at a byte boundary inside the accented character.
    private static void streamed(Peer peer) throws Exception {
        String record = "{\"message\":{\"role\":\"assistant\",\"content\":\"Café\"},\"done\":false}\n"
                + "{\"message\":{\"role\":\"assistant\",\"content\":\"!\"},\"done\":true}";
        int split = record.indexOf('é') + 1;
        byte[] bytes = record.getBytes(StandardCharsets.UTF_8);
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        out.write("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n".getBytes(StandardCharsets.US_ASCII));
        int begin = 0;
        for (int end : new int[]{split, record.indexOf('\n')+2, bytes.length}) {
            out.write((Integer.toHexString(end-begin)+"\r\n").getBytes(StandardCharsets.US_ASCII));
            out.write(bytes, begin, end-begin);
            out.write("\r\n".getBytes(StandardCharsets.US_ASCII));
            begin = end;
        }
        out.write("0\r\n\r\n".getBytes(StandardCharsets.US_ASCII));
        peer.response = out.toByteArray();
        peer.ready.countDown();
    }

    private void picker(Main main, String name) {
        ShadowActivity shadow = Shadow.extract(main);
        var picker = shadow.getNextStartedActivityForResult();
        assertEquals(DocumentSave.SAVE, picker.requestCode);
        assertEquals(Intent.ACTION_CREATE_DOCUMENT, picker.intent.getAction());
        assertEquals(name, picker.intent.getStringExtra(Intent.EXTRA_TITLE));
        main.onActivityResult(DocumentSave.SAVE, Activity.RESULT_CANCELED, null);
    }

    void exercise(Main main, View root, BlockingQueue<Reply> external) throws Exception {
        assertFalse(ChatExchange.allowed("GET", ChatExchange.ORIGIN + "/api/chat", new byte[0]));
        assertFalse(ChatExchange.allowed("POST", ChatExchange.ORIGIN + "/api/tags", new byte[]{1}));
        assertFalse(ChatExchange.allowed("GET", ChatExchange.ORIGIN + "/api/tags?url=x", new byte[0]));
        assertTrue(calls.isEmpty());
        assertNotNull(root.findViewWithTag("offline"));
        assertEquals("Local Chat", main.getTitle());
        tap(root, "connect");
        called("GET /api/tags").reply(302, MODELS);
        await(() -> root.findViewWithTag("failed") != null);
        assertTrue(calls.isEmpty());
        tap(root, "connect");
        called("GET /api/tags").reply(200, MODELS);
        await(() -> root.findViewWithTag("models") != null);
        View page = (View)root.getParent();
        resize(page, 392, 852);
        assertEquals("sample", label(root, "name-0"));
        assertEquals("3.3 GB", label(root, "size-0"));
        assertTrue(root.findViewWithTag("name-0").getWidth() > 0);
        tap(root, "model-0");
        assertEquals("sample", label(root, "selected"));
        assertFalse(root.findViewWithTag("review").isEnabled());
        EditText draft = root.findViewWithTag("draft");
        draft.setText("é".repeat(4100));
        assertEquals(4096, draft.getText().length());
        draft.setText("Tea?");
        tap(root, "review");
        resize(page, 392, 852);
        assertNotNull(root.findViewWithTag("outgoing"));
        assertTrue(root.findViewWithTag("send").getWidth() > 0);
        assertTrue(calls.isEmpty());
        assertTrue(main.dispatchKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, KeyEvent.KEYCODE_ESCAPE)));
        assertTrue(draft.isFocused());
        tap(root, "review");
        tap(root, "send");
        Peer ask = called("POST /api/chat");
        JSONObject one = body(ask);
        assertEquals("sample", one.getString("model"));
        assertFalse(one.getBoolean("stream"));
        assertEquals(1, one.getJSONArray("messages").length());
        assertEquals("Tea?", one.getJSONArray("messages").getJSONObject(0).getString("content"));
        ask.reply(200, GREEN);
        await(() -> root.findViewWithTag("reply") != null);
        assertEquals("Green.", label(root, "reply"));
        tap(root, "copy-reply");
        assertEquals("Green.", main.getSystemService(ClipboardManager.class).getPrimaryClip().getItemAt(0).getText());
        tap(root, "save-reply");
        picker(main, "Model reply.md");
        tap(root, "new-message");
        assertEquals("", label(root, "draft"));
        draft.setText("Next");
        tap(root, "review");
        tap(root, "include");
        tap(root, "stream");
        tap(root, "send");
        Peer next = called("POST /api/chat");
        JSONObject three = body(next);
        assertTrue(three.getBoolean("stream"));
        assertEquals(3, three.getJSONArray("messages").length());
        assertEquals("Green.", three.getJSONArray("messages").getJSONObject(1).getString("content"));
        streamed(next);
        await(() -> root.findViewWithTag("reply") != null && "Café!".equals(label(root, "reply")));
        tap(root, "older");
        assertEquals("Green.", label(root, "reply"));
        tap(root, "latest");
        tap(root, "export-chat");
        tap(root, "save-chat");
        picker(main, "Conversation.json");
        tap(root, "export-format");
        tap(root, "save-markdown");
        picker(main, "Conversation.md");
        tap(root, "cancel-export");
        tap(root, "new-message");
        draft.setText("Stop");
        tap(root, "review");
        tap(root, "send");
        Peer slow = called("POST /api/chat");
        tap(root, "stop");
        await(slow::isClosed);
        assertTrue(label(root,"uncertain").contains("Stopped."));
        main.onBackPressed();
        assertFalse(main.isFinishing());
        tap(root, "stay");
        main.onBackPressed();
        tap(root, "discard");
        assertTrue(main.isFinishing());
        assertTrue(calls.isEmpty());
        assertTrue(external.isEmpty());
    }
}
