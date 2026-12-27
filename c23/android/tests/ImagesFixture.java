package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.drawable.BitmapDrawable;
import android.view.View;
import android.widget.ImageView;
import android.widget.TextView;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketAddress;
import java.nio.charset.StandardCharsets;
import java.util.UUID;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.function.BooleanSupplier;
import org.robolectric.shadows.ShadowLooper;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class ImagesFixture implements Streams.Factory {
    static void identity(View root, BlockingQueue<Reply> network) throws Exception {
        assertTrue(Native.modern());
        String id = ((TextView)awaitTag(root, "identity")).getText().toString();
        assertEquals(id, UUID.fromString(id).toString());
        for (int i = 0; i < 2; i++) {
            tap(root, "refresh");
            assertTrue(Native.requestToken(0) > 0);
            assertEquals("local:processIdentity", Native.decode(Native.requestUrl(0)));
            assertEquals(id, ((TextView)awaitTag(root, "identity")).getText().toString());
        }
        assertTrue(network.isEmpty());
    }

    private final AtomicInteger shared = new AtomicInteger(), fast = new AtomicInteger();
    private final CountDownLatch slow = new CountDownLatch(1), cancelled = new CountDownLatch(1);
    private final byte[] small = png(40, 20), large = png(320, 160);
    private volatile String bad;

    private static byte[] png(int width, int height) {
        Bitmap b = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        b.eraseColor(Color.BLACK);
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        assertTrue(b.compress(Bitmap.CompressFormat.PNG, 100, out));
        b.recycle();
        return out.toByteArray();
    }

    private static InputStream response(int code, byte[] body) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        String head = "HTTP/1.1 " + code + " Reply\r\nContent-Length: " + body.length + "\r\n\r\n";
        out.write(head.getBytes(StandardCharsets.US_ASCII));
        out.write(body);
        return new ByteArrayInputStream(out.toByteArray());
    }

    private static byte[] rows() {
        StringBuilder json = new StringBuilder("[");
        for (int i = 0; i < 12; i++) {
            if (i != 0) json.append(',');
            json.append("{\"id\":").append(i).append(",\"url\":\"http://127.0.0.1:1/")
                    .append(i == 11 ? "slow" : "image").append("\"}");
        }
        return json.append(']').toString().getBytes(StandardCharsets.UTF_8);
    }

    @Override public Socket create() {
        return new Socket() {
            private final ByteArrayOutputStream out = new ByteArrayOutputStream();
            @Override public void connect(SocketAddress address, int timeout) {
                InetSocketAddress target = (InetSocketAddress)address;
                if (!target.getAddress().getHostAddress().equals("127.0.0.1") || target.getPort() != 1
                        || timeout <= 0) bad = address.toString();
            }
            @Override public void setSoTimeout(int ms) { if (ms <= 0) bad = "timeout"; }
            @Override public ByteArrayOutputStream getOutputStream() { return out; }
            @Override public InputStream getInputStream() throws IOException {
                String request = new String(out.toByteArray(), StandardCharsets.US_ASCII);
                if (!request.contains("Host: 127.0.0.1:1\r\n")) bad = request;
                String route = request.split(" HTTP/", 2)[0];
                switch (route) {
                    case "GET /rows": return response(200, rows());
                    case "GET /image": shared.incrementAndGet(); return response(200, large);
                    case "GET /fast": fast.incrementAndGet(); return response(200, small);
                    case "GET /fail": return response(503, new byte[0]);
                    case "GET /slow":
                        slow.countDown();
                        try { Thread.sleep(60000); }
                        catch (InterruptedException e) { cancelled.countDown(); }
                        return response(200, large);
                    default:
                        bad = request;
                        throw new IOException("Unexpected endpoint");
                }
            }
        };
    }

    private void waitFor(BooleanSupplier condition) throws Exception {
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(25);
        do {
            ShadowLooper.idleMainLooper();
            assertNull(bad);
            if (condition.getAsBoolean()) return;
            Thread.sleep(5);
        } while (System.nanoTime() < end);
        fail("Image not ready");
    }

    void exercise(View root, BlockingQueue<Reply> requests) throws Exception {
        assertTrue(Native.modern());
        ImageView first = (ImageView)awaitTag(root, "photo-0");
        ImageView last = root.findViewWithTag("photo-11");
        ImageView natural = root.findViewWithTag("intrinsic");
        ImageView asset = root.findViewWithTag("asset");
        ImageView symbol = root.findViewWithTag("symbol");
        waitFor(() -> first.getDrawable() != null && natural.getDrawable() != null
                && asset.getDrawable() != null && slow.getCount() == 0);
        resize((View)root.getParent(), 402, 920);
        assertEquals(dp(root, 40), natural.getWidth());
        assertEquals(dp(root, 20), natural.getHeight());
        assertEquals(dp(root, 80), asset.getWidth());
        assertEquals(dp(root, 40), asset.getHeight());
        assertEquals("Favourite", symbol.getContentDescription());
        assertEquals(Color.RED, symbol.getImageTintList().getDefaultColor());
        assertNotNull(symbol.getDrawable());
        assertNull(root.findViewWithTag("photo-10").getContentDescription());
        assertEquals("Photo 11", last.getContentDescription());
        assertNull(last.getDrawable());
        ImageView.ScaleType[] fits = {ImageView.ScaleType.FIT_XY, ImageView.ScaleType.FIT_CENTER,
                ImageView.ScaleType.CENTER_CROP, ImageView.ScaleType.CENTER, ImageView.ScaleType.CENTER_INSIDE};
        for (int i = 0; i < 11; i++) {
            ImageView photo = root.findViewWithTag("photo-" + i);
            assertSame(((BitmapDrawable)first.getDrawable()).getBitmap(), ((BitmapDrawable)photo.getDrawable()).getBitmap());
            assertEquals(i < 5 ? fits[i] : ImageView.ScaleType.FIT_CENTER, photo.getScaleType());
            assertEquals(dp(root, 80), photo.getHeight());
            assertEquals(dp(root, 80), photo.getWidth());
            assertEquals(dp(root, 88 * (i / 3)), photo.getTop());
            assertEquals(dp(root, 88 * (i % 3)), photo.getLeft());
            assertEquals(Color.BLUE, photo.getImageTintList().getDefaultColor());
        }
        assertNull(root.findViewWithTag("photo-12"));
        tap(root, "cache");
        assertEquals(Color.RED, first.getImageTintList().getDefaultColor());
        tap(root, "repoint");
        waitFor(() -> cancelled.getCount() == 0 && last.getDrawable() != null);
        assertSame(((BitmapDrawable)natural.getDrawable()).getBitmap(), ((BitmapDrawable)last.getDrawable()).getBitmap());
        assertEquals(1, fast.get());
        assertEquals(1, shared.get());
        displayed(root, "Bundled image loaded");
        displayed(root, "Remote image: HTTP 503");
        tap(root, "retire");
        assertNull(root.findViewWithTag("photo-0"));
        assertNull(root.findViewWithTag("photo-11"));
        assertNull(first.getDrawable());
        assertNull(last.getDrawable());
        assertTrue(requests.isEmpty());
    }
}
