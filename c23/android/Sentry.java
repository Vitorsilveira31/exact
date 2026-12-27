package dev.exact.c23;

import android.os.Handler;
import android.os.Looper;
import java.io.BufferedInputStream;
import java.io.IOException;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.util.UUID;

import static java.nio.charset.StandardCharsets.US_ASCII;

/** Dedicated transport for the original Sentry Local checkout demo.
 * The C document supplies every envelope, including the synthetic user.
 * The host never collects logs, screenshots, identifiers or device data. */
final class Sentry {
    private static final String PATH = "/api/1/envelope/?sentry_key=public&sentry_version=7";
    private static final Handler main = new Handler(Looper.getMainLooper());
    private static final int[] pending = new int[Native.serviceCount()];
    private static Sentry current;
    private final Streams.Factory sockets;
    private final Runnable refresh;

    Sentry(Streams.Factory sockets, Runnable refresh) {
        this.sockets = sockets;
        this.refresh = refresh;
        current = this;
    }

    void destroy() {
        if (current == this) current = null;
    }

    private static boolean send(Streams.Factory sockets, byte[] message) {
        if (message.length == 0 || message.length > 8192) return false;
        try (Socket socket = sockets.create()) {
            socket.connect(new InetSocketAddress(InetAddress.getByAddress(new byte[]{127, 0, 0, 1}), 48761), 5000);
            socket.setSoTimeout(10000);
            String headers = "POST " + PATH + " HTTP/1.1\r\nHost: 127.0.0.1:48761\r\n"
                    + "Connection: close\r\nContent-Type: text/plain\r\nCache-Control: no-store\r\n"
                    + "Content-Length: " + message.length + "\r\n\r\n";
            var out = socket.getOutputStream();
            out.write(headers.getBytes(US_ASCII));
            out.write(message);
            out.flush();
            var in = new BufferedInputStream(socket.getInputStream());
            int status = Streams.status(in);
            Streams.headers(in);
            return status >= 200 && status < 300;
        } catch (IOException | IllegalArgumentException | SecurityException e) {
            return false;
        }
    }

    private static void submit(Streams.Factory sockets, int slot, int token, byte[] message) {
        // Each service has at most one outstanding request. A rotation
        // replaces the Activity but keeps the process-local C document.
        pending[slot] = token;
        new Thread(() -> {
            boolean ok = send(sockets, message);
            main.post(() -> {
                if (pending[slot] != token) return;
                pending[slot] = 0;
                Native.clock();
                if (Native.reportFinish(slot, token, ok ? 1 : 0) != 0 && current != null)
                    current.refresh.run();
            });
        }, "Sentry Local").start();
    }

    void sync() {
        if (current != this) return;
        boolean changed = false;
        for (int i = 0; i < pending.length; i++) {
            int token = Native.serviceToken(i);
            if (token <= 0 || token == pending[i]) continue;
            Native.clock();
            long now = System.currentTimeMillis();
            if ("startReporting".equals(Native.decode(Native.serviceName(i)))) {
                changed |= Native.reportStart(i, token, now - Native.nowMs()) != 0;
            } else {
                byte[] id = UUID.randomUUID().toString().replace("-", "").getBytes(US_ASCII);
                byte[] envelope = Native.reportEnvelope(i, token, id, now);
                submit(sockets, i, token, envelope);
            }
        }
        if (changed) refresh.run();
    }
}
