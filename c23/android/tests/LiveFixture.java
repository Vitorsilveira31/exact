package dev.exact.c23;

import android.view.View;
import android.widget.EditText;
import android.widget.ListView;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.IOException;
import java.io.PipedInputStream;
import java.io.PipedOutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketAddress;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;
import org.json.JSONObject;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// The optional socket build uses an in-memory peer; fixture mode must
// never open one. The only files are in Robolectric's private sandbox.
final class LiveFixture implements Streams.Factory {
    private final BlockingQueue<Peer> peers = new LinkedBlockingQueue<>();
    private static void layout(View root) { resize((View)root.getParent(), 530, 990); }
    @Override public Socket create() throws IOException { return new Peer(); }

    private final class Peer extends Socket {
        final PipedInputStream incoming = new PipedInputStream(8192);
        final PipedOutputStream wire = new PipedOutputStream(incoming);
        final BlockingQueue<byte[]> frames = new LinkedBlockingQueue<>();
        final ByteArrayOutputStream sent = new ByteArrayOutputStream() {
            @Override public void flush() {
                if (upgrade == null) {
                    upgrade = new String(toByteArray(), StandardCharsets.US_ASCII);
                    peers.add(Peer.this);
                } else frames.add(toByteArray());
                reset();
            }
        };
        String upgrade;
        InetSocketAddress target;
        volatile boolean closed;
        Peer() throws IOException {}
        @Override public void connect(SocketAddress endpoint, int timeout) { target = (InetSocketAddress)endpoint; }
        @Override public void setSoTimeout(int timeout) {}
        @Override public PipedInputStream getInputStream() { return incoming; }
        @Override public ByteArrayOutputStream getOutputStream() { return sent; }
        @Override public void close() throws IOException {
            closed = true;
            wire.close();
            incoming.close();
        }

        void handshake() throws IOException {
            String key = upgrade.split("Sec-WebSocket-Key: ", 2)[1].split("\r\n", 2)[0];
            String reply = "HTTP/1.1 101 Switching Protocols\r\nConnection: Upgrade\r\nUpgrade: websocket\r\n"
                    + "Sec-WebSocket-Accept: " + Streams.accept(key) + "\r\n\r\n";
            wire.write(reply.getBytes(StandardCharsets.US_ASCII));
            wire.flush();
        }

        void message(JSONObject json) throws IOException {
            byte[] bytes = json.toString().getBytes(StandardCharsets.UTF_8);
            wire.write(129);
            if (bytes.length < 126) wire.write(bytes.length);
            else {
                wire.write(126);
                wire.write(bytes.length >>> 8);
                wire.write(bytes.length);
            }
            wire.write(bytes);
            wire.flush();
        }

        JSONObject receive() throws Exception {
            waitFor(() -> !frames.isEmpty());
            byte[] data = frames.remove();
            assertEquals(129, data[0] & 255);
            assertEquals(128, data[1] & 128);
            int size = data[1] & 127;
            int pos = size == 126 ? 4 : 2;
            if (pos == 4) size = ((data[2] & 255) << 8) | (data[3] & 255);
            assertEquals(size + pos + 4, data.length);
            for (int j = 0; j < size; j++) data[j + pos + 4] ^= data[pos + (j & 3)];
            return new JSONObject(new String(data, pos + 4, size, StandardCharsets.UTF_8));
        }
    }

    private static void waitFor(BooleanSupplier ready) throws Exception {
        long timeout = System.nanoTime() + TimeUnit.SECONDS.toNanos(18);
        do {
            frames(2);
            if (ready.getAsBoolean()) return;
            Thread.sleep(10);
        } while (System.nanoTime() < timeout);
        fail("No delivery from the message fixture");
    }

    private static void persisted(Main main) throws Exception {
        File file = Store.path(main, Native.decode(Native.socketUrl()));
        byte[] snapshot = Native.storeData();
        assertTrue(snapshot.length > 0 && snapshot.length < 1024);
        waitFor(() -> {
            try { return Arrays.equals(snapshot, Files.readAllBytes(file.toPath())); }
            catch (IOException e) { return false; }
        });
        assertEquals(0, Native.storeLoad(Arrays.copyOf(snapshot, snapshot.length - 1)));
        assertEquals(1, Native.storeLoad(Files.readAllBytes(file.toPath())));
        assertArrayEquals(snapshot, Native.storeData());
    }

    void exercise(Main main, View root) throws Exception {
        assertTrue(Native.usesStore());
        tap(root, "prepare-1000");
        tap(root, "open");
        frames(4);
        layout(root);
        assertEquals("200 loaded / 1000 total", label(root, "range"));
        History transcript = root.findViewWithTag("transcript");
        ListView rows = (ListView)transcript.getChildAt(0);
        assertEquals(200, rows.getCount());
        assertEquals(199, rows.getLastVisiblePosition());
        assertEquals("Message 1000", label(rows, "message-seed-1000"));
        EditText field = root.findViewWithTag("draft");
        if (!Native.decode(Native.socketUrl()).isEmpty()) {
            tap(root, "connect");
            waitFor(() -> !peers.isEmpty());
            Peer peer = peers.remove();
            assertEquals("127.0.0.1", peer.target.getAddress().getHostAddress());
            assertEquals("ws://127.0.0.1:" + peer.target.getPort(), Native.decode(Native.socketUrl()));
            peer.handshake();
            JSONObject resume = peer.receive();
            assertEquals("resume", resume.getString("type"));
            assertEquals(1000, resume.getInt("after"));
            assertTrue(resume.getString("sender").matches("[0-9a-f]{32}"));
            JSONObject incoming = new JSONObject().put("type", "message").put("sender", "server")
                    .put("id", "example").put("sequence", 1001).put("body", "Olá 💡");
            peer.message(incoming);
            peer.message(incoming);
            waitFor(() -> label(root, "range").equals("200 loaded / 1001 total"));
            assertEquals("1 unread", label(root, "unread"));
            field.setText("Mensagem simulada");
            tap(root, "send");
            JSONObject send = peer.receive();
            assertEquals("send", send.getString("type"));
            assertEquals("Mensagem simulada", send.getString("body"));
            assertEquals("1 queued", label(root, "queued"));
            peer.message(send.put("type", "ack").put("sender", resume.getString("sender")).put("sequence", 1002));
            waitFor(() -> label(root, "queued").equals("0 queued"));
            assertEquals("200 loaded / 1002 total", label(root, "range"));
            tap(root, "disconnect");
            assertTrue(peer.closed);
            persisted(main);
            return;
        }

        for (int i = 0; i < 60 && rows.canScrollList(-1); i++) rows.scrollListBy(-rows.getHeight() + 1);
        frames(5);
        layout(root);
        assertEquals("Message 801", label(rows, "message-seed-801"));
        assertTrue(rows.getFirstVisiblePosition() > 90);
        tap(root, "latest");
        frames(4);
        layout(root);
        assertEquals("Message 1000", label(rows, "message-seed-1000"));
        tap(root, "arrive");
        assertEquals("1 unread", label(root, "unread"));
        tap(root, "read");
        assertEquals("0 unread", label(root, "unread"));
        tap(root, "offline");
        field.setText("  Escrito sem rede 🎉  ");
        tap(root, "send");
        assertEquals("", field.getText().toString());
        assertEquals("1 queued", label(root, "queued"));
        persisted(main);
        tap(root, "online");
        frames(5);
        assertEquals("200 loaded / 1002 total", label(root, "range"));
        assertEquals("0 queued", label(root, "queued"));
        tap(root, "close");
        tap(root, "prepare-100000");
        tap(root, "open");
        frames(5);
        layout(root);
        assertEquals("Message 100000", label(rows, "message-seed-100000"));
        assertEquals("200 loaded / 100000 total", label(root, "range"));
        persisted(main);
        assertTrue(peers.isEmpty());
    }
}
