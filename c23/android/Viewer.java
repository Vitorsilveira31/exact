package dev.exact.c23;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;
import java.io.BufferedInputStream;
import java.io.ByteArrayOutputStream;
import java.io.EOFException;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.util.concurrent.atomic.AtomicReference;

import static java.nio.charset.StandardCharsets.US_ASCII;
import static java.nio.charset.StandardCharsets.UTF_8;

/** Local MJPEG viewer for the original workshop monitor. The transport is
 * receive-only. Interaction messages go to the current C document. */
final class Viewer extends View {
    private static final int LIMIT = 8 << 20;
    private static final String SOURCE = "http://127.0.0.1:8090/frames";
    private final int node;
    private final Streams.Factory sockets;
    private final Runnable refresh;
    private final Paint paint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final RectF box = new RectF();
    private final Runnable retry = this::start;
    private final Runnable timeout = () -> lost("No video for three seconds");
    private Receiver receiver;
    private Bitmap picture;
    private int angle;
    private boolean enabled, resumed, paused, stalled, waiting, interactive, touching, refusing;

    Viewer(Context context, int node, Streams.Factory sockets, Runnable refresh) {
        super(context);
        this.node = node;
        this.sockets = sockets;
        this.refresh = refresh;
        setBackgroundColor(0xff000000);
    }

    void active(boolean active) {
        resumed = active;
        sync();
    }

    void update(Forma style) {
        setContentDescription(style.prop(node, "description"));
        int next = (int)Forma.number(style.prop(node, "rotation"));
        boolean stop = "true".equals(style.prop(node, "paused"));
        if (stop != paused || angle != next) {
            paused = stop;
            angle = next;
            stalled = false;
            disconnect();
        }
        interactive = "true".equals(style.prop(node, "interactive"));
        enabled = SOURCE.equals(style.prop(node, "source")) && "mjpeg".equals(style.prop(node, "format"))
                && angle >= 0 && angle <= 270 && angle % 90 == 0;
        if (!refusing && "true".equals(style.prop(node, "relay"))) {
            refusing = true;
            post(() -> {
                refusing = false;
                if (resumed && "true".equals(style.prop(node, "relay")))
                    event(32768, "Check the loopback receiver and VIEWER_INPUT_TOKEN.");
            });
        }
        sync();
    }

    @Override public void onVisibilityAggregated(boolean visible) {
        super.onVisibilityAggregated(visible);
        if (visible) sync();
        else disconnect();
    }

    @Override protected void onSizeChanged(int w, int h, int oldW, int oldH) {
        super.onSizeChanged(w, h, oldW, oldH);
        sync();
    }

    private boolean allowed() {
        return enabled && resumed && !paused && isShown() && getWidth() > 0 && getHeight() > 0;
    }

    private void sync() {
        if (!allowed()) disconnect();
        else if (receiver == null && !waiting) start();
    }

    private void start() {
        waiting = false;
        if (!allowed() || receiver != null) return;
        receiver = new Receiver();
        postDelayed(timeout, 3000);
        new Thread(receiver, "Workshop MJPEG").start();
    }

    private void event(int kind, String value) {
        Native.clock();
        if (Native.event(node, kind, value.getBytes(UTF_8)) != 0) refresh.run();
    }

    private void show(Bitmap image) {
        removeCallbacks(timeout);
        postDelayed(timeout, 3000);
        int w = image.getWidth(), h = image.getHeight();
        boolean changed = picture == null || w != picture.getWidth() || h != picture.getHeight();
        picture = image;
        invalidate();
        if (changed) {
            stalled = false;
            setFocusableInTouchMode(interactive);
            event(65536, "{\"width\":" + w + ",\"height\":" + h + "}");
        }
    }

    private void disconnect() {
        removeCallbacks(retry);
        removeCallbacks(timeout);
        waiting = touching = false;
        Receiver old = receiver;
        receiver = null;
        if (old != null) old.stop();
        picture = null;
        setFocusable(false);
        invalidate();
    }

    private void lost(String reason) {
        disconnect();
        waiting = true;
        postDelayed(retry, 500);
        if (!stalled) {
            stalled = true;
            event(262144, reason);
        }
    }

    private boolean bounds() {
        if (picture == null) return false;
        float w = angle % 180 == 0 ? picture.getWidth() : picture.getHeight();
        float h = angle % 180 == 0 ? picture.getHeight() : picture.getWidth();
        float k = Math.min(getWidth()/w, getHeight()/h);
        float x = (getWidth() - w*k)/2, y = (getHeight() - h*k)/2;
        box.set(x, y, x+w*k, y+h*k);
        return true;
    }

    @Override protected void onDraw(Canvas canvas) {
        if (!bounds()) return;
        canvas.save();
        canvas.translate(box.centerX(), box.centerY());
        canvas.rotate(angle);
        float w = angle % 180 == 0 ? box.width() : box.height();
        float h = angle % 180 == 0 ? box.height() : box.width();
        canvas.drawBitmap(picture, null, new RectF(-w/2, -h/2, w/2, h/2), paint);
        canvas.restore();
        if (isFocused()) {
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(4 * getResources().getDisplayMetrics().density);
            paint.setColor(0xff3478f6);
            canvas.drawRect(0, 0, getWidth(), getHeight(), paint);
        }
    }

    @Override protected void onFocusChanged(boolean focus, int direction, android.graphics.Rect old) {
        super.onFocusChanged(focus, direction, old);
        if (picture != null && interactive) event(131072, "{\"kind\":\"" + (focus ? "focus" : "blur") + "\"}");
        invalidate();
    }

    @Override public boolean onTouchEvent(MotionEvent e) {
        if (!interactive || !bounds()) return false;
        int action = e.getActionMasked();
        String kind;
        if (action == MotionEvent.ACTION_DOWN) {
            if (!box.contains(e.getX(), e.getY())) return false;
            requestFocus();
            getParent().requestDisallowInterceptTouchEvent(true);
            touching = true;
            kind = "pointerdown";
        } else if (!touching) return false;
        else if (action == MotionEvent.ACTION_MOVE) kind = "pointermove";
        else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            touching = false;
            getParent().requestDisallowInterceptTouchEvent(false);
            kind = action == MotionEvent.ACTION_UP ? "pointerup" : "pointercancel";
        } else return true;
        float u = Math.min(1, Math.max(0, (e.getX() - box.left) / box.width()));
        float v = Math.min(1, Math.max(0, (e.getY() - box.top) / box.height()));
        float x = angle == 90 ? v : angle == 180 ? 1-u : angle == 270 ? 1-v : u;
        float y = angle == 90 ? 1-u : angle == 180 ? 1-v : angle == 270 ? u : v;
        event(131072, "{\"kind\":\"" + kind + "\",\"x\":" + x + ",\"y\":" + y + "}");
        return true;
    }

    private final class Receiver implements Runnable {
        volatile boolean cancelled;
        volatile Socket socket;
        final AtomicReference<Bitmap> latest = new AtomicReference<>();

        void stop() {
            cancelled = true;
            Socket stream = socket;
            if (stream != null) try { stream.close(); } catch (IOException ignored) {}
        }

        @Override public void run() {
            try (Socket stream = sockets.create()) {
                socket = stream;
                if (cancelled) return;
                stream.connect(new InetSocketAddress(InetAddress.getByAddress(new byte[]{127,0,0,1}), 8090), 3000);
                stream.setSoTimeout(3500);
                String request = "GET /frames HTTP/1.1\r\nHost: 127.0.0.1:8090\r\n"
                        + "Cache-Control: no-store\r\nConnection: close\r\n\r\n";
                var out = stream.getOutputStream();
                out.write(request.getBytes(US_ASCII));
                out.flush();
                InputStream body = new BufferedInputStream(stream.getInputStream());
                if (Streams.status(body) != 200) throw new IOException();
                String encoding = Streams.headers(body).get("transfer-encoding");
                if (encoding != null) {
                    if (!"chunked".equalsIgnoreCase(encoding)) throw new IOException();
                    body = new Chunks(body);
                }
                while (!cancelled) {
                    byte[] bytes = jpeg(body);
                    BitmapFactory.Options dimensions = new BitmapFactory.Options();
                    dimensions.inJustDecodeBounds = true;
                    BitmapFactory.decodeByteArray(bytes, 0, bytes.length, dimensions);
                    int w = dimensions.outWidth, h = dimensions.outHeight;
                    if (w <= 0 || w > 8192 || h <= 0 || h > 8192 || (long)w*h > 16_777_216) throw new IOException();
                    Bitmap image = BitmapFactory.decodeByteArray(bytes, 0, bytes.length);
                    if (image == null) throw new IOException();
                    Bitmap old = latest.getAndSet(image);
                    if (old != null) old.recycle();
                    else post(() -> {
                        Bitmap next = latest.getAndSet(null);
                        if (receiver == this && !cancelled) show(next);
                    });
                }
            } catch (IOException | SecurityException | IllegalArgumentException e) {
                post(() -> {
                    if (receiver == this && !cancelled) lost("Stream interrupted");
                });
            }
        }
    }

    private static final class Chunks extends InputStream {
        final InputStream input;
        int remaining;
        boolean first = true;
        Chunks(InputStream input) { this.input = input; }
        @Override public int read() throws IOException {
            if (remaining == 0) {
                if (!first && !Streams.line(input).isEmpty()) throw new IOException();
                first = false;
                String length = Streams.line(input).split(";", 2)[0].trim();
                if (!length.matches("[0-9a-fA-F]{1,8}")) throw new IOException();
                long count = Long.parseLong(length, 16);
                if (count == 0) return -1;
                if (count > LIMIT + 65536) throw new IOException();
                remaining = (int)count;
            }
            remaining--;
            return input.read();
        }
    }

    private static int next(InputStream in, ByteArrayOutputStream bytes) throws IOException {
        if (bytes.size() >= LIMIT) throw new IOException();
        int b = in.read();
        if (b < 0) throw new EOFException();
        bytes.write(b);
        return b;
    }

    // Skip multipart headers. Parse marker lengths to avoid treating an
    // embedded thumbnail's end marker as the end of the camera frame.
    static byte[] jpeg(InputStream in) throws IOException {
        int last = -1, skipped = 0;
        for (;;) {
            int b = in.read();
            if (b < 0 || ++skipped > 65536) throw new EOFException();
            if (last == 255 && b == 216) break;
            last = b;
        }
        var bytes = new ByteArrayOutputStream();
        bytes.write(255);
        bytes.write(216);
        for (;;) {
            while (next(in, bytes) != 255) {}
            int marker;
            do { marker = next(in, bytes); } while (marker == 255);
            if (marker == 217) return bytes.toByteArray();
            if (marker == 216) throw new IOException();
            if (marker <= 1 || marker >= 208 && marker <= 215) continue;
            int n = next(in, bytes)*256 + next(in, bytes);
            if (n < 2 || n - 2 > LIMIT - bytes.size()) throw new IOException();
            for (int i = 2; i < n; i++) next(in, bytes);
        }
    }
}
