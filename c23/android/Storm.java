package dev.exact.c23;

import android.os.Handler;
import android.os.Looper;
import java.io.BufferedInputStream;
import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.concurrent.ArrayBlockingQueue;
import java.util.concurrent.Future;
import java.util.concurrent.ThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

import static dev.exact.c23.Native.decode;

// Two held reads can never starve the ordered admission / release queue.
// Validate the complete method and endpoint before connecting to loopback.
final class Storm {
    static final int SLOTS = 130;
    private static final int OPEN = SLOTS - 2;
    private static final String DATA = "http://127.0.0.1:4319";
    private static final String CONTROL = "http://127.0.0.1:4320";
    private static final int LIMIT = 4096;
    private final ThreadPoolExecutor held = pool(2);
    private final ThreadPoolExecutor commands = pool(1);
    private final Request[] calls = new Request[SLOTS];
    private final Streams.Factory factory;
    private final Runnable refresh;
    private final Handler main = new Handler(Looper.getMainLooper());
    private boolean queued, destroyed;

    Storm(Streams.Factory factory, Runnable refresh) {
        this.factory = factory;
        this.refresh = refresh;
    }

    private static ThreadPoolExecutor pool(int n) {
        var pool = new ThreadPoolExecutor(n, n, 30, TimeUnit.SECONDS, new ArrayBlockingQueue<>(SLOTS));
        pool.allowCoreThreadTimeOut(true);
        return pool;
    }

    void destroy() {
        destroyed = true;
        for (Request call : calls) if (call != null) call.close();
        held.shutdownNow();
        commands.shutdownNow();
        main.removeCallbacksAndMessages(null);
    }

    void sync() {
        if (destroyed) return;
        for (int i = 0; i < SLOTS; i++) {
            if (calls[i] == null || calls[i].token == Native.requestToken(i)) continue;
            calls[i].close();
            calls[i] = null;
        }
        held.purge();
        commands.purge();
        for (int i = 0; i < SLOTS; i++) {
            if (calls[i] != null || Native.requestToken(i) <= 0) continue;
            Request call = new Request(i);
            calls[i] = call;
            call.future = (i < OPEN ? held : commands).submit(call);
        }
    }

    private void update() {
        if (queued) return;
        queued = true;
        main.post(() -> {
            queued = false;
            if (!destroyed) refresh.run();
        });
    }

    static byte[] body(InputStream in, java.util.Map<String, String> headers, int limit) throws IOException {
        String transfer = headers.getOrDefault("transfer-encoding", "");
        boolean chunks = transfer.equalsIgnoreCase("chunked");
        if (!transfer.isEmpty() && (!chunks || headers.containsKey("content-length"))) throw new IOException();
        byte[] bytes = new byte[limit + 1];
        int used = 0;
        boolean untilClose = !chunks && !headers.containsKey("content-length");
        do {
            long size = chunks ? Long.parseLong(Streams.line(in).split(";", 2)[0].trim(), 16)
                    : untilClose ? bytes.length : Long.parseLong(headers.get("content-length"));
            if (size < 0) throw new IOException();
            if (size == 0) break;
            if (size > bytes.length - used) return bytes;
            while (size > 0) {
                int n = in.read(bytes, used, (int) size);
                if (n < 0) {
                    if (untilClose) return Arrays.copyOf(bytes, used);
                    throw new EOFException();
                }
                size -= n;
                used += n;
            }
            if (used > limit) return bytes;
            if (chunks && !Streams.line(in).isEmpty()) throw new IOException();
        } while (chunks);
        return Arrays.copyOf(bytes, used);
    }

    private final class Request implements Runnable {
        private final int slot, token;
        private final String method, url;
        private Future<?> future;
        private volatile Socket socket;
        private volatile boolean cancelled;

        Request(int i) {
            slot = i;
            token = Native.requestToken(i);
            method = decode(Native.requestMethod(i));
            url = decode(Native.requestUrl(i));
        }

        void close() {
            cancelled = true;
            future.cancel(true);
            Socket current = socket;
            if (current != null) {
                try { current.close(); } catch (IOException ignored) {}
            }
        }

        private boolean valid(String path) {
            if (slot < OPEN) return method.equals("GET") && path.matches("/api/hold[?]wave=[0-9]+&lane=" + slot);
            if (slot == OPEN) return method.equals("POST") && path.matches("/api/open[?]count=[0-9]+&errors=[0-9]+");
            return method.equals("POST") && path.matches("/api/release[?]wave=[0-9]+")
                    || method.equals("GET") && path.equals("/api/stats");
        }

        private void reply(int status, byte[] bytes) {
            if (cancelled) return;
            main.post(() -> {
                if (destroyed || calls[slot] != this) return;
                calls[slot] = null;
                if (Native.respondStatus(slot, token, status, bytes) != 0) update();
            });
        }

        @Override public void run() {
            String host = slot < OPEN ? DATA : CONTROL;
            if (!url.startsWith(host) || !valid(url.substring(host.length()))) {
                reply(0, null);
                return;
            }
            try (Socket endpoint = factory.create()) {
                socket = endpoint;
                if (cancelled) return;
                InetAddress local = InetAddress.getByAddress(new byte[] {127, 0, 0, 1});
                endpoint.connect(new InetSocketAddress(local, slot < OPEN ? 4319 : 4320), 5000);
                if (slot >= OPEN) endpoint.setSoTimeout(10000);
                String request = method + " " + url.substring(host.length()) + " HTTP/1.1\r\nHost: "
                        + host.substring("http://".length()) + "\r\nConnection: close\r\n"
                        + "Cache-Control: no-store\r\nAccept: application/json\r\n"
                        + (method.equals("POST") ? "Content-Length: 0\r\n" : "") + "\r\n";
                var out = endpoint.getOutputStream();
                out.write(request.getBytes(StandardCharsets.US_ASCII));
                out.flush();
                InputStream in = new BufferedInputStream(endpoint.getInputStream());
                int status = Streams.status(in);
                reply(status, status == 200 ? body(in, Streams.headers(in), LIMIT) : null);
            } catch (IOException | SecurityException | IllegalArgumentException e) {
                reply(0, null);
            }
        }
    }
}
