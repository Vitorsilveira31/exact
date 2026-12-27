package dev.exact.c23;

import android.graphics.drawable.GradientDrawable;
import android.view.View;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.PipedInputStream;
import java.io.PipedOutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketAddress;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.Base64;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class StreamFixture implements Streams.Factory {
    private final BlockingQueue<Peer> peers = new LinkedBlockingQueue<>();
    @Override public Socket create() throws IOException { return new Peer(); }

    // In-memory socket pair. No network traffic or local server.
    private final class Peer extends Socket {
        final PipedInputStream replies = new PipedInputStream(4096);
        final PipedOutputStream sender = new PipedOutputStream(replies);
        final ByteArrayOutputStream requests = new ByteArrayOutputStream() {
            @Override public void flush() {
                if (request == null) {
                    request = new String(toByteArray(), StandardCharsets.US_ASCII);
                    peers.add(Peer.this);
                }
            }
        };
        String request;
        InetSocketAddress address;
        volatile boolean closed;

        Peer() throws IOException {}
        @Override public void connect(SocketAddress target, int timeout) { address = (InetSocketAddress) target; }
        @Override public void setSoTimeout(int ms) {}
        @Override public InputStream getInputStream() { return replies; }
        @Override public OutputStream getOutputStream() { return requests; }
        @Override public void close() throws IOException {
            closed = true;
            replies.close();
            sender.close();
        }

        void send(String text) throws IOException {
            sender.write(text.getBytes(StandardCharsets.US_ASCII));
            sender.flush();
        }

        void avcc() throws IOException {
            byte[] data = {0,0,0,5,1,1,66,(byte)224,30, 0,0,0,2,2,1, 0,0,0,3,3,2,3};
            send("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");
            for (byte b : data) {
                send("1\r\n");
                sender.write(b);
                send("\r\n");
            }
        }

        void semu() throws Exception {
            String key = request.split("Sec-WebSocket-Key: ", 2)[1].split("\r\n", 2)[0];
            byte[] hash = MessageDigest.getInstance("SHA-1").digest(
                    (key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").getBytes(StandardCharsets.US_ASCII));
            send("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                    + "Sec-WebSocket-Accept: " + Base64.getEncoder().encodeToString(hash) + "\r\n\r\n");
            // Split one SEMU message in the middle of the header. Interleave a ping.
            sender.write(new byte[]{2,8,'S','E','M','U',1,1,0,0, (byte)137,1,42, (byte)128,16,
                    0,0,0,1, 0,0,0,8, 0,0,0,1,0x67,66,(byte)224,30});
            sender.flush();
        }
    }

    private Peer request() throws Exception {
        Peer peer = peers.poll(10, TimeUnit.SECONDS);
        assertNotNull(peer);
        assertEquals("127.0.0.1", peer.address.getAddress().getHostAddress());
        assertEquals(4340, peer.address.getPort());
        assertTrue(peer.request.contains("Host: 127.0.0.1:4340\r\n"));
        return peer;
    }

    private static void await(BooleanSupplier condition) throws Exception {
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(10);
        while (System.nanoTime() < end) {
            frames(1);
            if (condition.getAsBoolean()) return;
            Thread.sleep(5);
        }
        fail("Timed out waiting for stream delivery");
    }

    void exercise(View root) throws Exception {
        View spinner = root.findViewWithTag("spinner");
        assertEquals(3, Native.streamCount());
        assertEquals(0, Native.streamToken(0));
        assertNotEquals(0, ((GradientDrawable) spinner.getBackground()).getColor().getDefaultColor());
        frames(10);
        float angle = spinner.getRotation();
        frames(10);
        assertNotEquals(angle, spinner.getRotation(), .01);
        tap(root, "ios-split");
        Peer split = request();
        assertTrue(split.request.startsWith("GET /ios/stream.avcc?split=1024 HTTP/1.1"));
        split.avcc();
        await(() -> Native.streamFrames(0) == 2);
        assertEquals("a live", label(root, "a"));
        assertEquals(16667., Native.streamTimestamp(0), 0);
        int token = Native.streamToken(0);
        tap(root, "duo");
        assertTrue(split.closed);
        assertEquals(0, Native.streamError(0, token, "stale"));
        for (int i = 0; i < 3; i++) {
            Peer peer = request();
            if (peer.request.startsWith("GET /android ")) peer.semu();
            else peer.avcc();
        }
        await(() -> Native.streamFrames(0) == 2 && Native.streamFrames(1) == 2 && Native.streamFrames(2) == 1);
        assertEquals("a live", label(root, "a"));
        assertEquals("b live", label(root, "b"));
        assertEquals("c live", label(root, "c"));
        assertEquals(4294967304., Native.streamTimestamp(2), 0);
        tap(root, "stop");
        for (String tag : new String[]{"a", "b", "c"}) assertEquals("", label(root, tag));
        for (String mode : new String[]{"three-ios", "three-android", "android", "ios"}) {
            tap(root, mode);
            int n = mode.startsWith("three") ? 3 : 1;
            for (int j = 0; j < n; j++) {
                Peer peer = request();
                assertTrue(peer.request.startsWith(mode.endsWith("ios") ? "GET /ios/" : "GET /android "));
                peer.send("HTTP/1.1 302 Found\r\nLocation: /other\r\n\r\n");
            }
            await(() -> Native.streamToken(0) == 0 && Native.streamToken(1) == 0 && Native.streamToken(2) == 0);
            assertEquals("connection failed", label(root, "a"));
            assertTrue(peers.isEmpty());
            tap(root, "stop");
        }
    }
}
