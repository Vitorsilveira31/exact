package dev.exact.c23;

import android.view.View;
import android.widget.EditText;
import java.nio.charset.StandardCharsets;
import java.util.HashSet;
import java.util.concurrent.BlockingQueue;
import org.json.JSONObject;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class SentryFixture extends LoopbackFixture {
    private final HashSet<String> ids = new HashSet<>();

    private JSONObject exchange(String kind, String service, int status) throws Exception {
        Peer peer = receive(48761);
        String request = peer.out.toString("UTF-8");
        assertTrue(request.startsWith("POST /api/1/envelope/?sentry_key=public&sentry_version=7 HTTP/1.1\r\n"));
        assertTrue(request.contains("Content-Type: text/plain\r\n"));
        String body = request.substring(request.indexOf("\r\n\r\n") + 4);
        assertTrue(request.contains("Content-Length: " + body.getBytes(StandardCharsets.UTF_8).length + "\r\n"));
        String[] lines = body.split("\n");
        assertEquals(3, lines.length);
        JSONObject head = new JSONObject(lines[0]);
        JSONObject data = new JSONObject(lines[2]);
        String id = head.getString("event_id");
        assertEquals("http://public@127.0.0.1:48761/1", head.getString("dsn"));
        assertTrue(id.matches("[0-9a-f]{32}"));
        assertTrue(ids.add(id));
        assertEquals(id, data.getString("event_id"));
        assertEquals(kind, new JSONObject(lines[1]).getString("type"));
        int slot = 0;
        while (slot < Native.serviceCount() && !service.equals(Native.decode(Native.serviceName(slot)))) slot++;
        assertTrue(slot < Native.serviceCount());
        int i = slot;
        assertTrue(Native.serviceToken(i) > 0);
        peer.reply(status, "{}");
        await(() -> Native.serviceToken(i) == 0);
        return data;
    }

    void exercise(View root, BlockingQueue<Reply> external) throws Exception {
        frames(8);
        JSONObject first = exchange("transaction", "checkoutDisplayed", 202);
        assertEquals("Checkout", first.getString("transaction"));
        JSONObject metrics = first.getJSONObject("measurements");
        double initial = metrics.getJSONObject("time_to_initial_display").getDouble("value");
        double full = metrics.getJSONObject("time_to_full_display").getDouble("value");
        assertTrue(initial >= 0);
        assertTrue(full >= initial);
        tap(root, "send");
        assertFalse(root.findViewWithTag("message").isEnabled());
        displayed(root, "Capturing event...");
        JSONObject error = exchange("event", "applyCoupon", 200);
        assertEquals("CheckoutError", error.getJSONObject("exception").getJSONArray("values")
                .getJSONObject(0).getString("type"));
        assertEquals("demo-customer", error.getJSONObject("user").getString("id"));
        String id = label(root, "event-id");
        assertEquals(error.getString("event_id"), id);
        EditText field = root.findViewWithTag("note");
        field.setText("   ");
        assertFalse(root.findViewWithTag("feedback").isEnabled());
        String message = "  no \"coupon\" • café  ";
        field.setText(message);
        tap(root, "feedback");
        exchange("feedback", "sendFeedback", 503);
        displayed(root, "Couldn’t capture feedback. Try again.");
        assertEquals(message, field.getText().toString());
        tap(root, "feedback");
        JSONObject ack = exchange("feedback", "sendFeedback", 204);
        JSONObject feedback = ack.getJSONObject("contexts").getJSONObject("feedback");
        assertEquals(id, feedback.getString("associated_event_id"));
        assertNotEquals(id, ack.getString("event_id"));
        assertEquals(message.trim(), feedback.getString("message"));
        assertNotNull(root.findViewWithTag("feedback-sent"));
        tap(root, "message");
        exchange("event", "sendMessage", 302);
        displayed(root, "No event ID. Check the reporting settings.");
        tap(root, "message");
        JSONObject info = exchange("event", "sendMessage", 201);
        assertEquals("Checkout opened", info.getString("message"));
        assertFalse(info.has("user"));
        assertEquals(info.getString("event_id"), label(root, "event-id"));
        assertEquals("", label(root, "note"));
        frames(8);
        assertTrue(calls.isEmpty());
        assertTrue(external.isEmpty());
    }
}
