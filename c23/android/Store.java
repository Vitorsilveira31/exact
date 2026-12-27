package dev.exact.c23;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.AtomicFile;
import android.util.Log;
import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.EOFException;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.URI;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.Base64;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import static dev.exact.c23.Native.decode;

// The process owns the C document. A recreated Activity reconnects the
// transport and leaves the current document and queued disk writes intact.
final class Store {
    private static final int LIMIT = 4 * 1024 * 1024;
    private static Persistence storage;
    private final Streams.Factory factory;
    private final Runnable refresh;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final ExecutorService network = Executors.newFixedThreadPool(2);
    private final String url;
    private Peer active;

    Store(Context context, Streams.Factory factory, Runnable refresh) {
        this.factory = factory;
        this.refresh = refresh;
        url = decode(Native.socketUrl());
        if (storage == null) {
            File file = path(context, url);
            storage = new Persistence(new AtomicFile(file));
            storage.restore();
            byte[] nonce = new byte[16];
            new SecureRandom().nextBytes(nonce);
            StringBuilder id = new StringBuilder(32);
            for (byte b : nonce) {
                id.append(Character.forDigit((b & 255) >>> 4, 16));
                id.append(Character.forDigit(b & 15, 16));
            }
            Native.storeClient(id.toString());
        }
    }

    static File path(Context context, String url) {
        String mode = url.isEmpty() ? "fixture" : "socket-" + URI.create(url).getPort();
        return new File(context.getNoBackupFilesDir(), "live-" + mode + ".bin");
    }

    static class Persistence {
        private final AtomicFile file;
        private final ExecutorService disk = Executors.newSingleThreadExecutor();
        private byte[] pending;
        private boolean writing;
        private boolean writable = true;
        private volatile int version = -1;
        Persistence(AtomicFile file) { this.file = file; }

        int limit() { return LIMIT; }
        int revision() { return Native.storeVersion(); }
        byte[] snapshot() { return Native.storeData(); }
        boolean load(byte[] data) { return Native.storeLoad(data) != 0; }
        void failure(boolean reading) {
            Log.w("Exact", reading ? "Unable to load the message store. Keeping the existing file."
                                   : "Unable to persist the message store.");
        }

        void restore() {
            try (FileInputStream in = file.openRead()) {
                long n = in.getChannel().size();
                if (n <= 0 || n > limit()) throw new IOException();
                byte[] bytes = new byte[(int)n];
                int off = 0;
                while (off < n) {
                    int read = in.read(bytes, off, (int)n - off);
                    if (read <= 0) throw new EOFException();
                    off += read;
                }
                if (!load(bytes)) throw new IOException();
                version = revision();
            } catch (FileNotFoundException firstLaunch) {
                // The first mutation creates the snapshot.
            } catch (IOException failure) {
                writable = false;
                failure(true);
            }
        }

        synchronized void persist() {
            int current = revision();
            if (!writable || version == current) return;
            byte[] bytes = snapshot();
            if (bytes == null || bytes.length == 0 || bytes.length > limit()) return;
            version = current;
            pending = bytes;
            if (!writing) {
                writing = true;
                disk.execute(this::write);
            }
        }

        private void write() {
            for (;;) {
                byte[] next;
                synchronized (this) {
                    next = pending;
                    pending = null;
                    if (next == null) {
                        writing = false;
                        return;
                    }
                }
                FileOutputStream stream = null;
                try {
                    stream = file.startWrite();
                    stream.write(next);
                    file.finishWrite(stream);
                } catch (IOException e) {
                    file.failWrite(stream);
                    version = -1;
                    failure(false);
                }
            }
        }
    }

    void sync() {
        storage.persist();
        int token = Native.socketToken();
        if (active != null && active.token != token) {
            active.stop();
            active = null;
        }
        if (token <= 0) return;
        if (active == null) {
            active = new Peer(token);
            network.execute(active);
        }
        Peer current = active;
        for (int i = 0; i < 2; i++) {
            byte[] frame = Native.socketFrame();
            if (frame == null || frame.length == 0) break;
            Native.socketPop();
            network.execute(() -> {
                try {
                    current.send(1, frame);
                } catch (IOException failed) {
                    current.breakConnection();
                }
            });
        }
    }

    void destroy() {
        storage.persist();
        if (active != null) active.stop();
        active = null;
        network.shutdownNow();
    }

    private final class Peer implements Runnable {
        final int token;
        final SecureRandom random = new SecureRandom();
        volatile boolean stopped;
        volatile Socket socket;
        volatile OutputStream out;
        Peer(int token) { this.token = token; }

        void breakConnection() {
            Socket endpoint = socket;
            if (endpoint != null) {
                try { endpoint.close(); } catch (IOException ignored) {}
            }
        }

        void stop() {
            stopped = true;
            breakConnection();
        }

        // A single outstanding main-thread delivery bounds memory during bursts.
        void event(String kind, byte[] bytes) throws InterruptedException {
            CountDownLatch consumed = new CountDownLatch(1);
            ui.post(() -> {
                try {
                    if (active == this && !stopped && Native.socketEvent(token, kind, bytes) != 0) refresh.run();
                } finally { consumed.countDown(); }
            });
            consumed.await();
        }

        @Override public void run() {
            String status = "error";
            try (Socket endpoint = factory.create()) {
                socket = endpoint;
                if (stopped) return;
                if (!url.matches("ws://127[.]0[.]0[.]1:[0-9]{1,5}")) throw new IOException();
                int port = URI.create(url).getPort();
                if (port < 1 || port > 65535) throw new IOException();
                InetAddress loopback = InetAddress.getByAddress(new byte[]{127, 0, 0, 1});
                endpoint.connect(new InetSocketAddress(loopback, port), 5000);
                endpoint.setSoTimeout(10000);
                InputStream in = new BufferedInputStream(endpoint.getInputStream());
                out = endpoint.getOutputStream();
                byte[] nonce = new byte[16];
                random.nextBytes(nonce);
                String key = Base64.getEncoder().encodeToString(nonce);
                String request = "GET / HTTP/1.1\r\nHost: 127.0.0.1:" + port
                        + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13"
                        + "\r\nSec-WebSocket-Key: " + key + "\r\n\r\n";
                out.write(request.getBytes(StandardCharsets.US_ASCII));
                out.flush();
                if (Streams.status(in) != 101) throw new IOException();
                var headers = Streams.headers(in);
                if (!"websocket".equalsIgnoreCase(headers.get("upgrade"))
                        || !"upgrade".equalsIgnoreCase(headers.get("connection"))
                        || !Streams.accept(key).equals(headers.get("sec-websocket-accept")))
                    throw new IOException();
                endpoint.setSoTimeout(0);
                event("open", null);
                receive(in);
                status = "close";
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
                return;
            } catch (IOException | RuntimeException ignored) {
                // The Contract exposes transport failure and its retry action.
            }
            if (!stopped) {
                try { event(status, null); }
                catch (InterruptedException e) { Thread.currentThread().interrupt(); }
            }
        }

        private synchronized void send(int opcode, byte[] payload) throws IOException {
            if (stopped) return;
            int length = payload.length;
            if (length > 16384 || out == null) throw new IOException();
            byte[] mask = new byte[4];
            random.nextBytes(mask);
            out.write(128 | opcode);
            if (length < 126) out.write(128 | length);
            else {
                out.write(128 | 126);
                out.write(length >>> 8);
                out.write(length & 255);
            }
            out.write(mask);
            byte[] masked = new byte[length];
            for (int j = 0; j < length; j++) masked[j] = (byte)(payload[j] ^ mask[j & 3]);
            out.write(masked);
            out.flush();
        }

        private void receive(InputStream in) throws IOException, InterruptedException {
            ByteArrayOutputStream message = new ByteArrayOutputStream();
            boolean fragmented = false;
            while (!stopped) {
                int first = Streams.read(in), length = Streams.read(in);
                boolean fin = (first & 128) != 0;
                int op = first & 15;
                if ((first & 112) != 0 || length >= 127) throw new IOException();
                if (op >= 8) {
                    if (!fin || length > 125 || op > 10 || (op == 8 && length == 1)) throw new IOException();
                    byte[] body = new byte[length];
                    for (int j = 0; j < length; j++) body[j] = (byte)Streams.read(in);
                    if (op == 8) { send(8, body); return; }
                    if (op == 9) send(10, body);
                    continue;
                }
                if (op != (fragmented ? 0 : 1)) throw new IOException();
                if (length == 126) {
                    length = Streams.read(in) * 256 + Streams.read(in);
                    if (length < 126) throw new IOException();
                }
                if (message.size() + length > 16384) throw new IOException();
                for (int j = 0; j < length; j++) {
                    int value = Streams.read(in);
                    if (value == 0) throw new IOException();
                    message.write(value);
                }
                fragmented = !fin;
                if (fin) {
                    byte[] bytes = message.toByteArray();
                    StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(bytes));
                    event("message", bytes);
                    message.reset();
                }
            }
        }
    }
}
