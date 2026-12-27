package dev.exact.c23;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketAddress;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;
import org.robolectric.shadows.ShadowLooper;

import static org.junit.Assert.*;

class LoopbackFixture implements Streams.Factory {
    final BlockingQueue<Peer> calls = new LinkedBlockingQueue<>();
    @Override public Socket create() { return new Peer(); }

    final class Peer extends Socket {
        final ByteArrayOutputStream out = new ByteArrayOutputStream();
        final CountDownLatch ready = new CountDownLatch(1);
        InetSocketAddress target;
        int timeout;
        byte[] response;

        @Override public void connect(SocketAddress address, int ms) { target = (InetSocketAddress)address; }
        @Override public void setSoTimeout(int ms) { timeout = ms; }
        @Override public ByteArrayOutputStream getOutputStream() { return out; }
        @Override public InputStream getInputStream() throws IOException {
            calls.add(this);
            try {
                if (!ready.await(60, TimeUnit.SECONDS)) throw new IOException("Missing fixture reply");
            } catch (InterruptedException e) { throw new IOException(e); }
            return new ByteArrayInputStream(response);
        }

        void reply(int status, String body) {
            String head = "HTTP/1.1 " + status + " Reply\r\nContent-Length: "
                    + body.getBytes(StandardCharsets.UTF_8).length + "\r\n\r\n";
            response = (head + body).getBytes(StandardCharsets.UTF_8);
            ready.countDown();
        }
    }

    static void await(BooleanSupplier done) throws Exception {
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(25);
        do {
            // Traversal barriers can defer a socket reply until the next vsync.
            ShadowLooper.idleMainLooper(1, TimeUnit.MILLISECONDS);
            if (done.getAsBoolean()) return;
            Thread.sleep(5);
        } while (System.nanoTime() < end);
        fail("Missing local reply");
    }

    Peer receive(int port) throws Exception {
        await(() -> !calls.isEmpty());
        Peer peer = calls.remove();
        assertEquals("127.0.0.1", peer.target.getAddress().getHostAddress());
        assertEquals(port, peer.target.getPort());
        assertTrue(peer.timeout > 0);
        String request = peer.out.toString("UTF-8");
        assertTrue(request.contains(" HTTP/1.1\r\nHost: 127.0.0.1:" + port + "\r\n"));
        assertFalse(request.contains("Authorization:"));
        assertFalse(request.contains("Cookie:"));
        return peer;
    }
}
