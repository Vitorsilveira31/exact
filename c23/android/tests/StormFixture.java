package dev.exact.c23;

import android.view.View;
import android.widget.EditText;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketAddress;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.BooleanSupplier;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// The simulated fixture holds two reads open until a request on the
// separate control connection releases the wave. No real sockets connect.
final class StormFixture implements Streams.Factory {
    private volatile int wave;
    private volatile CountDownLatch release;
    private volatile String bad;
    private final AtomicInteger active = new AtomicInteger(), cancelled = new AtomicInteger();
    private final AtomicInteger peak = new AtomicInteger(), delivered = new AtomicInteger();

    @Override public Socket create() { return new Peer(); }

    private static InputStream reply(int status, String text) {
        String response = "HTTP/1.1 " + status + " Reply\r\nContent-Length: " + text.length() + "\r\n\r\n" + text;
        return new ByteArrayInputStream(response.getBytes(StandardCharsets.US_ASCII));
    }

    private final class Peer extends Socket {
        private final ByteArrayOutputStream output = new ByteArrayOutputStream();
        private InetSocketAddress endpoint;

        @Override public void connect(SocketAddress address, int timeout) { endpoint = (InetSocketAddress) address; }
        @Override public void setSoTimeout(int ms) {}
        @Override public ByteArrayOutputStream getOutputStream() { return output; }
        @Override public InputStream getInputStream() throws IOException {
            String request = new String(output.toByteArray(), StandardCharsets.US_ASCII);
            String route = request.split(" HTTP/", 2)[0];
            if (!"127.0.0.1".equals(endpoint.getAddress().getHostAddress()) ||
                    !request.contains("Cache-Control: no-store\r\n") ||
                    route.startsWith("POST") && !request.endsWith("Content-Length: 0\r\n\r\n"))
                bad = request;
            if (endpoint.getPort() == 4320) {
                if (route.startsWith("POST /api/open?")) {
                    int current = ++wave;
                    int length = current <= 2 ? 128 : 6;
                    if (!route.equals("POST /api/open?count=" + length + "&errors=50")) bad = route;
                    release = new CountDownLatch(1);
                    return reply(200, "{\"id\":" + current + ",\"count\":" + length + "}");
                }
                if (route.equals("GET /api/stats"))
                    return reply(200, "{\"received\":2,\"held\":2,\"issued\":0}");
                if (route.equals("POST /api/release?wave=" + wave) || route.equals("POST /api/release?wave=0")) {
                    release.countDown();
                    return reply(200, "{\"message\":\"released\"}");
                }
            }
            if (endpoint.getPort() != 4319 || !route.startsWith("GET /api/hold?wave=" + wave + "&lane=")) {
                bad = route;
                return reply(400, "");
            }
            int lane = Integer.parseInt(route.split("&lane=")[1]);
            peak.accumulateAndGet(active.incrementAndGet(), Math::max);
            try {
                if (!release.await(40, TimeUnit.SECONDS)) throw new IOException();
            } catch (InterruptedException e) {
                cancelled.incrementAndGet();
                throw new IOException(e);
            } finally {
                active.decrementAndGet();
            }
            delivered.incrementAndGet();
            if (wave == 3) {
                if (lane == 0) return reply(200, "{");
                if (lane == 1) return reply(200, "{}");
                if (lane == 2) return reply(200, "x".repeat(4097));
                if (lane == 3) return reply(302, "");
                if (lane == 4) throw new IOException();
            }
            String data = "{\"wave\":" + wave + ",\"lane\":" + lane
                    + ",\"value\":\"wave " + wave + " lane " + lane + "\"}";
            return reply(lane % 2 == 0 ? 200 : 503, data);
        }
    }

    private void await(BooleanSupplier condition) throws Exception {
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(30);
        do {
            frames(1);
            assertNull(bad);
            if (condition.getAsBoolean()) return;
            Thread.sleep(5);
        } while (System.nanoTime() < end);
        fail("Waiting for storm " + wave + " with " + active + " held, " + delivered + " delivered");
    }

    void exercise(View root) throws Exception {
        assertEquals(130, Native.requestCount());
        tap(root, "count-128");
        tap(root, "errors-50");
        tap(root, "start-wave");
        await(() -> active.get() == 2);
        assertEquals("128 pending lanes", label(root, "pending-count"));
        assertEquals("Pending — no current result yet", label(root, "result-127"));
        int token = Native.requestToken(6);
        tap(root, "navigate-away");
        assertNotNull(root.findViewWithTag("away-screen"));
        assertNull(root.findViewWithTag("results"));
        await(() -> cancelled.get() == 2);
        tap(root, "start-wave");
        await(() -> active.get() == 2);
        assertNotEquals(token, Native.requestToken(6));
        assertEquals(0, Native.respondStatus(6, token, 503, null));
        ((EditText) root.findViewWithTag("stress-input")).setText("while held");
        tap(root, "interact");
        tap(root, "inspect-fixture");
        await(() -> root.findViewWithTag("fixture-counts") != null);
        assertEquals("Fixture snapshot: 2 received · 0 responses issued · 2 held", label(root, "fixture-counts"));
        tap(root, "release-wave");
        await(() -> label(root, "pending-count").equals("0 pending lanes"));
        assertEquals(2, peak.get());
        assertEquals("released", label(root, "fixture-message"));
        assertEquals("VALID · wave 2 lane 0", label(root, "result-0"));
        assertEquals("FAILED · HTTP 503", label(root, "result-127"));
        assertEquals("64 valid successes in this wave", label(root, "valid-count"));
        assertEquals("64 failed or invalid replies in this wave", label(root, "failed-count"));
        assertEquals("while held", label(root, "stress-echo"));
        assertEquals("Still interactive: 1 click", label(root, "interaction-count"));
        frames(34);
        assertEquals("Lifetime: 256 requests emitted · 128 current-ticket replies parsed",
                label(root, "lifetime-counts"));
        tap(root, "count-6");
        tap(root, "start-wave");
        await(() -> wave == 3 && active.get() == 2);
        tap(root, "release-all");
        await(() -> label(root, "pending-count").equals("0 pending lanes"));
        assertEquals("FAILED · Malformed fixture JSON", label(root, "result-0"));
        assertEquals("FAILED · Invalid wave, lane or payload", label(root, "result-1"));
        assertEquals("FAILED · Oversized fixture reply", label(root, "result-2"));
        assertEquals("FAILED · HTTP 302", label(root, "result-3"));
        assertEquals("FAILED · Transport Network", label(root, "result-4"));
        assertEquals(134, delivered.get());
    }
}
