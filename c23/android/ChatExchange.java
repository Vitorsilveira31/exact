package dev.exact.c23;

import java.io.BufferedInputStream;
import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Map;
import java.util.concurrent.CountDownLatch;
import org.json.JSONException;
import org.json.JSONObject;

/** One operation requested by the Local Chat Contract. The worker never
 * reads the draft or any JNI state. All deliveries cross the UI thread. */
final class ChatExchange implements Runnable {
    static final String ORIGIN = "http://127.0.0.1:11434";
    private final Main main;
    private final Streams.Factory sockets;
    private final int slot, token;
    private final String method, url, extensionHeaders;
    private final byte[] body;
    private volatile Socket active;
    private volatile boolean cancelled;

    ChatExchange(Main main, Streams.Factory sockets, int slot, int token,
                 String method, String url, byte[] body) {
        this.main = main;
        this.sockets = sockets;
        this.slot = slot;
        this.extensionHeaders = new Native.Headers(slot).lines();
        this.token = token;
        this.method = method;
        this.url = url;
        this.body = body;
    }

    void cancel() {
        cancelled = true;
        Socket socket = active;
        if (socket != null) {
            try { socket.close(); } catch (IOException ignored) {}
        }
    }

    static boolean allowed(String method, String url, byte[] body) {
        if ("GET".equals(method)) return (ORIGIN + "/api/tags").equals(url) && body.length == 0;
        return "POST".equals(method) && (ORIGIN + "/api/chat").equals(url)
                && body.length > 0 && body.length <= Native.MAX_RESPONSE;
    }

    private void finish(int status, byte[] data) {
        main.runOnUiThread(() -> {
            if (!cancelled && Native.respondStatus(slot, token, status, data) != 0) main.refreshRows();
        });
    }

    // Backpressure bounds the queued bytes and gives Stop a chance to
    // invalidate this token before we resume reading the socket.
    private void feed(byte[] data, boolean end) throws InterruptedException, IOException {
        if (cancelled) throw new InterruptedException();
        CountDownLatch delivered = new CountDownLatch(1);
        boolean[] accepted = {false};
        main.runOnUiThread(() -> {
            try {
                if (!cancelled && Native.chatFeed(slot, token, data, end) != 0) {
                    accepted[0] = true;
                    main.refreshRows();
                }
            } finally {
                delivered.countDown();
            }
        });
        delivered.await();
        if (!accepted[0]) throw new IOException("Rejected stream");
    }

    private void stream(InputStream input, Map<String,String> headers) throws IOException, InterruptedException {
        String transfer = headers.getOrDefault("transfer-encoding", "");
        boolean chunks = transfer.equalsIgnoreCase("chunked");
        boolean length = headers.containsKey("content-length");
        if (!transfer.isEmpty() && (!chunks || length)) throw new IOException("Ambiguous body framing");
        feed(null, false);
        byte[] bytes = new byte[8192];
        boolean untilClose = !chunks && !length;
        do {
            long size = chunks ? Long.parseLong(Streams.line(input).split(";",2)[0].trim(),16)
                    : untilClose ? Long.MAX_VALUE : Long.parseLong(headers.get("content-length"));
            if (size < 0) throw new IOException("Invalid length");
            if (size == 0) break;
            while (size > 0) {
                if (cancelled) throw new InterruptedException();
                int n = input.read(bytes, 0, (int)Math.min(size, bytes.length));
                if (n < 0) {
                    if (!untilClose) throw new EOFException();
                    break;
                }
                if (n == 0) throw new IOException("Empty read");
                feed(Arrays.copyOf(bytes, n), false);
                size -= n;
            }
            if (chunks && !Streams.line(input).isEmpty()) throw new IOException("Invalid chunk");
        } while (chunks);
        feed(null, true);
    }

    @Override public void run() {
        if (!allowed(method,url,body)) { finish(0,null); return; }
        try (Socket socket = sockets.create()) {
            active = socket;
            if (cancelled) return;
            boolean streaming = body.length > 0 && new JSONObject(
                    new String(body, StandardCharsets.UTF_8)).getBoolean("stream");
            InetAddress here = InetAddress.getByAddress(new byte[]{127,0,0,1});
            socket.connect(new InetSocketAddress(here, 11434), 5000);
            socket.setSoTimeout(60000);
            String head = method + " " + url.substring(ORIGIN.length()) + " HTTP/1.1\r\n"
                    + "Host: 127.0.0.1:11434\r\nConnection: close\r\nCache-Control: no-store\r\n"
                    + extensionHeaders + "Accept: " + (streaming ? "application/x-ndjson" : "application/json") + "\r\n"
                    + (body.length > 0 ? "Content-Type: application/json\r\nContent-Length: " + body.length + "\r\n" : "")
                    + "\r\n";
            if (cancelled) return;
            var out = socket.getOutputStream();
            out.write(head.getBytes(StandardCharsets.US_ASCII));
            out.write(body);
            out.flush();
            InputStream input = new BufferedInputStream(socket.getInputStream());
            int status = Streams.status(input);
            var headers = Streams.headers(input);
            if (status / 100 != 2) { finish(status,null); return; }
            if (streaming) stream(input, headers);
            else {
                byte[] reply = Storm.body(input,headers,Native.MAX_RESPONSE);
                finish(status, reply.length > Native.MAX_RESPONSE ? null : reply);
            }
        } catch (IOException | JSONException | IllegalArgumentException | SecurityException failure) {
            if (!cancelled) finish(0,null);
        } catch (InterruptedException stopped) {
            Thread.currentThread().interrupt();
        } finally {
            active = null;
        }
    }
}
