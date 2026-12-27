package dev.exact.c23;

import java.io.BufferedInputStream;
import java.io.IOException;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.nio.charset.StandardCharsets;

final class Studio {
    static final String ORIGIN = "http://127.0.0.1:4740";

    static final class Result {
        final int status;
        final byte[] body;

        Result(int status, byte[] body) {
            this.status = status;
            this.body = body;
        }
    }

    // A card name occupies one URI component. No other destination,
    // authentication, session cookie or redirect is inferred by this host.
    private static boolean allowed(String method, String path, byte[] body) {
        if ("GET".equals(method)) return path.equals("/board") && body.length == 0;
        if (!"POST".equals(method)) return false;
        if (path.equals("/edit")) return body.length > 0 && body.length <= Native.MAX_RESPONSE;
        if (body.length != 0 || !(path.startsWith("/select/") || path.startsWith("/deselect/"))) return false;
        String name = path.substring(path.indexOf('/', 1) + 1);
        if (name.isEmpty() || name.length() > 2048 || name.equals(".") || name.equals("..")) return false;
        for (int i = 0; i < name.length(); i++) {
            char c = name.charAt(i);
            if (c >= 'a' && c <= 'z' || c >= 'A' && c <= 'Z' || c >= '0' && c <= '9'
                    || "-._~".indexOf(c) >= 0) continue;
            if (c != '%' || i + 2 >= name.length()) return false;
            int hi = Character.digit(name.charAt(++i), 16);
            int lo = Character.digit(name.charAt(++i), 16);
            if (hi < 0 || lo < 0) return false;
            int decoded = hi * 16 + lo;
            if (decoded < 32 || decoded == 127 || decoded == '/' || decoded == '\\' || decoded == '.') return false;
        }
        return true;
    }

    static Result fetch(Streams.Factory sockets, String method, String url, byte[] body, Native.Headers headers) {
        Result failed = new Result(0, null);
        boolean forms = url.startsWith(Forms.ORIGIN + "/");
        String origin = forms ? Forms.ORIGIN : ORIGIN;
        int port = forms ? 43189 : 4740;
        if (!url.startsWith(origin + "/")) return failed;
        String path = url.substring(origin.length());
        if (!(forms ? Forms.allowed(method, path, body) : allowed(method, path, body))) return failed;
        try (Socket endpoint = sockets.create()) {
            if (Thread.currentThread().isInterrupted()) return failed;
            endpoint.connect(new InetSocketAddress(InetAddress.getByAddress(new byte[]{127, 0, 0, 1}), port), 5000);
            endpoint.setSoTimeout(10000);
            String head = method + " " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + port + "\r\nConnection: close\r\n"
                    + "Cache-Control: no-store\r\nAccept: application/json\r\n" + headers.lines()
                    + (body.length == 0 ? "" : "Content-Type: application/json\r\n")
                    + (!"GET".equals(method) ? "Content-Length: " + body.length + "\r\n" : "") + "\r\n";
            var out = endpoint.getOutputStream();
            out.write(head.getBytes(StandardCharsets.US_ASCII));
            out.write(body);
            out.flush();
            var in = new BufferedInputStream(endpoint.getInputStream());
            int status = Streams.status(in);
            byte[] data = Storm.body(in, Streams.headers(in), Native.MAX_RESPONSE);
            return new Result(status, data.length > Native.MAX_RESPONSE ? null : data);
        } catch (IOException | IllegalArgumentException | SecurityException e) {
            return failed;
        }
    }
}
