package dev.exact.c23;

import android.graphics.Bitmap;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.PipedInputStream;
import java.io.PipedOutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.net.SocketAddress;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static java.nio.charset.StandardCharsets.US_ASCII;
import static org.junit.Assert.*;

final class ViewerFixture implements Streams.Factory {
    private final BlockingQueue<Feed> feeds = new LinkedBlockingQueue<>();
    private final class Feed extends Socket {
        final ByteArrayOutputStream out = new ByteArrayOutputStream();
        final PipedInputStream in = new PipedInputStream(16384);
        final PipedOutputStream video;
        InetSocketAddress endpoint;
        volatile boolean closed;
        Feed() throws IOException { video = new PipedOutputStream(in); }
        @Override public void connect(SocketAddress address, int ms) { endpoint = (InetSocketAddress)address; }
        @Override public void setSoTimeout(int ms) {}
        @Override public ByteArrayOutputStream getOutputStream() { return out; }
        @Override public InputStream getInputStream() {
            feeds.add(this);
            return in;
        }
        @Override public void close() throws IOException {
            closed = true;
            video.close();
            in.close();
        }
    }

    @Override public Socket create() throws IOException { return new Feed(); }

    private Feed receive() throws Exception {
        LoopbackFixture.await(() -> !feeds.isEmpty());
        Feed feed = feeds.remove();
        assertEquals(8090, feed.endpoint.getPort());
        assertEquals("127.0.0.1", feed.endpoint.getAddress().getHostAddress());
        String request = feed.out.toString("UTF-8");
        assertTrue(request.startsWith("GET /frames HTTP/1.1\r\nHost: 127.0.0.1:8090\r\n"));
        assertFalse(request.contains("Token"));
        assertFalse(request.contains("Authorization:"));
        return feed;
    }

    private static byte[] image() throws Exception {
        Bitmap picture = Bitmap.createBitmap(80, 40, Bitmap.Config.ARGB_8888);
        picture.eraseColor(0xff33aaaa);
        var encoded = new ByteArrayOutputStream();
        assertTrue(picture.compress(Bitmap.CompressFormat.JPEG, 95, encoded));
        byte[] jpeg = encoded.toByteArray();
        var data = new ByteArrayOutputStream();
        data.write("--frame\r\nContent-Type: image/jpeg\r\n\r\n".getBytes(US_ASCII));
        data.write(jpeg, 0, 2);
        // APP1 data contains a thumbnail start/end marker pair.
        data.write(new byte[]{-1, -31, 0, 6, -1, -40, -1, -39});
        data.write(jpeg, 2, jpeg.length - 2);
        return data.toByteArray();
    }

    private static void chunk(Feed feed, byte[] data, int start, int length) throws Exception {
        feed.video.write((Integer.toHexString(length) + "\r\n").getBytes(US_ASCII));
        feed.video.write(data, start, length);
        feed.video.write("\r\n".getBytes(US_ASCII));
        feed.video.flush();
    }

    void exercise(View root, BlockingQueue<Reply> external) throws Exception {
        resize((View)root.getParent(), 840, 920);
        Viewer picture = (Viewer)((ViewGroup)root).getChildAt(1);
        assertEquals("Workshop monitor", picture.getContentDescription());
        Feed first = receive();
        first.video.write(("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n"
                + "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n").getBytes(US_ASCII));
        byte[] bytes = image();
        chunk(first, bytes, 0, 12);
        chunk(first, bytes, 12, bytes.length - 12);
        LoopbackFixture.await(() -> {
            for (int i = 0; i < Native.count(); i++) if ("Live".equals(Native.decode(Native.text(i)))) return true;
            return false;
        });
        displayed(root, "Live");
        resize((View)root.getParent(), 840, 920);
        Bitmap frame = render(picture);
        int pixel = frame.getPixel(frame.getWidth()/2, frame.getHeight()/2);
        assertEquals(51, android.graphics.Color.red(pixel), 4);
        assertEquals(170, android.graphics.Color.blue(pixel), 4);
        assertEquals(0xff000000, frame.getPixel(10, 10));
        touch(picture, MotionEvent.ACTION_DOWN, 350, 235);
        displayed(root, "pointerdown");
        touch(picture, MotionEvent.ACTION_MOVE, 365, 240);
        displayed(root, "pointermove");
        touch(picture, MotionEvent.ACTION_UP, 365, 240);
        displayed(root, "pointerup");
        assertTrue(displayed(root, "Send input to loopback").performClick());
        frames(2);
        displayed(root, "Check the loopback receiver and VIEWER_INPUT_TOKEN.");
        assertTrue(feeds.isEmpty());
        assertTrue(displayed(root, "Pause").performClick());
        assertTrue(first.closed);
        displayed(root, "Paused");
        assertTrue(displayed(root, "Resume").performClick());
        Feed second = receive();
        second.video.write("HTTP/1.1 302 Found\r\nLocation: https://other.invalid/\r\n\r\n".getBytes(US_ASCII));
        second.video.flush();
        LoopbackFixture.await(() -> second.closed);
        frames(3);
        displayed(root, "Stream interrupted");
        assertTrue(feeds.isEmpty());
        assertTrue(displayed(root, "Pause").performClick());
        frames(40);
        assertTrue(feeds.isEmpty());
        assertTrue(external.isEmpty());
    }
}
