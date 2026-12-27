package dev.exact.c23;

import android.os.Handler;
import android.os.Looper;
import java.io.BufferedInputStream;
import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.security.SecureRandom;
import java.util.Base64;
import java.util.HashMap;
import java.util.Locale;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Future;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

// Loopback transport for the local fixture. No arbitrary hosts, DNS,
// redirects, global cleartext permission or codec on this path.
final class Streams {
    interface Factory { Socket create() throws IOException; }
    private static final String SERVER = "127.0.0.1:4340";
    private static final String IOS = "http://" + SERVER + "/ios/stream.avcc";
    private static final String ANDROID = "ws://" + SERVER + "/android";
    private static final String GUID = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    private static final int HEADER_LIMIT = 16384;
    private final Factory factory;
    private final Runnable refresh;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final Connection[] slots = new Connection[Native.streamCount()];
    private final ThreadPoolExecutor pool = new ThreadPoolExecutor(slots.length, slots.length,
            30, TimeUnit.SECONDS, new LinkedBlockingQueue<>());

    Streams(Factory factory, Runnable refresh) {
        this.factory = factory;
        this.refresh = refresh;
        pool.allowCoreThreadTimeOut(true);
    }

    void sync() {
        for (int i = 0; i < slots.length; i++) {
            int token = Native.streamToken(i);
            Connection current = slots[i];
            if (current != null && current.token == token) continue;
            if (current != null) current.stop();
            slots[i] = null;
            if (token == 0) continue;
            Connection next = new Connection(i, token, Native.decode(Native.streamUrl(i)));
            slots[i] = next;
            next.future = pool.submit(next);
        }
        pool.purge();
    }

    void destroy() {
        for (int i = 0; i < slots.length; i++) {
            if (slots[i] != null) slots[i].stop();
            slots[i] = null;
        }
        pool.shutdownNow();
        main.removeCallbacksAndMessages(null);
    }

    private static int read(InputStream in) throws IOException {
        int value = in.read();
        if (value < 0) throw new EOFException();
        return value;
    }

    static String line(InputStream in) throws IOException {
        StringBuilder value = new StringBuilder();
        while (value.length() < HEADER_LIMIT) {
            int next = read(in);
            if (next == '\r') {
                if (read(in) != '\n') throw new IOException();
                return value.toString();
            }
            value.append((char) next);
        }
        throw new IOException();
    }

    static int status(InputStream in) throws IOException {
        String status = line(in);
        if (!status.matches("HTTP/1[.][01] [1-5][0-9]{2}( .*)?")) throw new IOException();
        return Integer.parseInt(status.substring(9, 12));
    }

    static HashMap<String, String> headers(InputStream in) throws IOException {
        HashMap<String, String> result = new HashMap<>();
        int remaining = HEADER_LIMIT;
        while (remaining > 0) {
            String header = line(in);
            if (header.isEmpty()) return result;
            int sep = header.indexOf(':');
            if (sep < 1) throw new IOException();
            String key = header.substring(0, sep).trim().toLowerCase(Locale.ROOT);
            if (result.containsKey(key) && (key.equals("content-length") || key.equals("transfer-encoding")))
                throw new IOException();
            result.put(key, header.substring(sep + 1).trim());
            remaining -= header.length() + 2;
        }
        throw new IOException();
    }

    private static String accept(String key) throws IOException {
        try {
            byte[] hash = MessageDigest.getInstance("SHA-1").digest((key + GUID).getBytes(StandardCharsets.US_ASCII));
            return Base64.getEncoder().encodeToString(hash);
        } catch (NoSuchAlgorithmException e) {
            throw new IOException(e);
        }
    }

    private final class Connection implements Runnable {
        final int slot, token;
        final String url;
        final byte[] bytes = new byte[65536];
        Future<?> future;
        volatile Socket socket;
        volatile boolean stopped;
        SecureRandom random;

        Connection(int slot, int token, String url) {
            this.slot = slot;
            this.token = token;
            this.url = url;
        }

        void stop() {
            stopped = true;
            future.cancel(true);
            Socket active = socket;
            if (active != null) {
                try { active.close(); } catch (IOException ignored) {}
            }
        }

        @Override public void run() {
            try {
                boolean ws = url.equals(ANDROID);
                if (!ws && !url.equals(IOS) && !url.equals(IOS + "?split=1024")) throw new IOException();
                try (Socket endpoint = factory.create()) {
                    socket = endpoint;
                    if (stopped) return;
                    InetAddress local = InetAddress.getByAddress(new byte[] {127, 0, 0, 1});
                    endpoint.connect(new InetSocketAddress(local, 4340), 5000);
                    endpoint.setSoTimeout(15000);
                    InputStream in = new BufferedInputStream(endpoint.getInputStream());
                    OutputStream out = endpoint.getOutputStream();
                    String path = url.substring(url.indexOf(SERVER) + SERVER.length());
                    String request = "GET " + path + " HTTP/1.1\r\nHost: " + SERVER + "\r\n";
                    String key = "";
                    if (ws) {
                        random = new SecureRandom();
                        byte[] nonce = new byte[16];
                        random.nextBytes(nonce);
                        key = Base64.getEncoder().encodeToString(nonce);
                        request += "Connection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\n"
                                + "Sec-WebSocket-Key: " + key + "\r\n";
                    } else request += "Connection: close\r\n";
                    out.write((request + "\r\n").getBytes(StandardCharsets.US_ASCII));
                    out.flush();
                    if (ws) webSocket(in, out, key);
                    else http(in);
                }
                finish(null);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            } catch (IOException | SecurityException | IllegalArgumentException e) {
                finish("connection failed");
            }
        }

        private void finish(String reason) {
            if (!stopped) main.post(() -> {
                if (slots[slot] == this && Native.streamError(slot, token, reason) == 2) refresh.run();
            });
        }

        // Back pressure keeps at most one buffer in flight per stream.
        // Only the main thread accesses the C document.
        private void deliver(int count, boolean boundary) throws InterruptedException {
            if (stopped) throw new InterruptedException();
            CountDownLatch consumed = new CountDownLatch(1);
            main.post(() -> {
                try {
                    if (slots[slot] == this &&
                            Native.streamData(slot, token, bytes, count, boundary ? 1 : 0) == 2) refresh.run();
                } finally {
                    consumed.countDown();
                }
            });
            consumed.await();
        }

        private void payload(InputStream in, long size, boolean boundary) throws IOException, InterruptedException {
            if (size < 0) throw new IOException();
            if (size == 0 && boundary) deliver(0, true);
            while (size > 0) {
                int n = in.read(bytes, 0, (int) Math.min(bytes.length, size));
                if (n <= 0) throw new EOFException();
                size -= n;
                deliver(n, boundary && size == 0);
            }
        }

        private void http(InputStream in) throws IOException, InterruptedException {
            if (status(in) != 200) throw new IOException();
            var head = headers(in);
            if (head.containsKey("transfer-encoding")) {
                if (!"chunked".equalsIgnoreCase(head.get("transfer-encoding")) || head.containsKey("content-length"))
                    throw new IOException();
                while (true) {
                    long length = Long.parseLong(line(in).split(";", 2)[0].trim(), 16);
                    if (length == 0) return;
                    payload(in, length, false);
                    if (!line(in).isEmpty()) throw new IOException();
                }
            } else if (head.containsKey("content-length")) {
                payload(in, Long.parseLong(head.get("content-length")), false);
            } else {
                int n;
                while ((n = in.read(bytes)) > 0) deliver(n, false);
            }
        }

        private void control(InputStream in, OutputStream out, int opcode, int size) throws IOException {
            byte[] reply = new byte[6 + size];
            reply[0] = (byte) (0x80 | opcode);
            reply[1] = (byte) (0x80 | size);
            byte[] mask = new byte[4];
            random.nextBytes(mask);
            System.arraycopy(mask, 0, reply, 2, 4);
            for (int j = 0; j < size; j++) reply[6 + j] = (byte) (read(in) ^ mask[j % 4]);
            out.write(reply);
            out.flush();
        }

        private void webSocket(InputStream in, OutputStream out, String key) throws IOException, InterruptedException {
            if (status(in) != 101) throw new IOException();
            var head = headers(in);
            if (!"websocket".equalsIgnoreCase(head.get("upgrade")) ||
                    !"upgrade".equalsIgnoreCase(head.get("connection")) ||
                    !accept(key).equals(head.get("sec-websocket-accept"))) throw new IOException();
            boolean fragmented = false;
            while (true) {
                int first = read(in), next = read(in);
                boolean fin = (first & 0x80) != 0;
                int op = first & 15;
                if ((first & 0x70) != 0 || (next & 0x80) != 0) throw new IOException();
                if (op >= 8) {
                    if (!fin || next > 125) throw new IOException();
                    if (op == 8 || op == 9) {
                        control(in, out, op == 8 ? 8 : 10, next);
                        if (op == 8) return;
                    } else if (op == 10) {
                        for (int j = 0; j < next; j++) read(in);
                    } else throw new IOException();
                    continue;
                }
                // The fixture sends binary SEMU messages, possibly fragmented.
                if (op != (fragmented ? 0 : 2)) throw new IOException();
                long size = next;
                if (next >= 126) {
                    size = 0;
                    for (int j = 0; j < (next == 126 ? 2 : 8); j++) size = (size << 8) | read(in);
                }
                payload(in, size, fin);
                fragmented = !fin;
            }
        }
    }
}
