package dev.exact.c23;

import android.view.View;
import android.widget.ImageView;
import java.io.IOException;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import java.util.concurrent.atomic.AtomicInteger;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static dev.exact.c23.LoopbackFixture.await;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// The Android host has no site origin for a root-relative image URL.
@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35, qualifiers = "mdpi")
public final class ImageSourcesFixture {
    private static ImageView image(View root, String id, String url, String alt, int width, int height) {
        Images.Photo photo = root.findViewWithTag(id);
        assertNotNull(id, photo);
        assertEquals(id, Native.decode(Native.id(photo.node)));
        assertEquals(url, Native.decode(Native.text(photo.node)));
        assertEquals(alt, photo.getContentDescription());
        assertEquals(View.VISIBLE, photo.getVisibility());
        assertEquals(dp(root, width), photo.getWidth());
        assertEquals(dp(root, height), photo.getHeight());
        assertNull(Native.asset(photo.node));
        assertNull(photo.getDrawable());
        return photo;
    }

    private static void layout(View root) {
        root.measure(View.MeasureSpec.makeMeasureSpec(390, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(844, View.MeasureSpec.EXACTLY));
        root.layout(0, 0, 390, 844);
    }

    // Use the same keys and changing URLs as web/tests/wprops-browser.test.mjs.
    private static void products(View root, BlockingQueue<Reply> requests, int round) throws Exception {
        Reply reply = next(requests, "wprops.example");
        assertEquals("GET", reply.getRequestMethod());
        assertEquals("/rows", reply.getURL().getFile());
        reply.reply(200, "[{\"id\":\"1\",\"image\":\"/product-1-" + round + ".svg\"},"
                + "{\"id\":\"2\",\"image\":\"/product-2-" + round + ".svg\"}]");
        await(() -> Native.requestToken(0) == 0);
        layout(root);
        for (int id = 1; id <= 2; ++id) {
            View row = root.findViewWithTag("row-" + id);
            assertNotNull(row);
            image(row, "image-" + id, "/product-" + id + "-" + round + ".svg", "Product", 40, 20);
        }
    }

    @Test public void unresolvedImages() throws Exception {
        var activity = Robolectric.buildActivity(Main.class);
        var requests = new LinkedBlockingQueue<Reply>();
        activity.get().connections = url -> new Reply(url, requests);
        var sockets = new AtomicInteger();
        activity.get().sockets = () -> {
            sockets.incrementAndGet();
            throw new IOException("Unexpected image connection");
        };
        activity.setup();
        try {
            View root = activity.get().findViewById(android.R.id.content);
            layout(root);
            if ("web-fixture/nodes".equals(System.getProperty("contract"))) {
                ImageView photo = image(root, "image", "/image.svg", "An orange square and a blue circle", 80, 40);
                assertEquals(ImageView.ScaleType.FIT_CENTER, photo.getScaleType());
            } else {
                image(root, "state-image", "/first.svg", "State image", 40, 20);
                assertNull(root.findViewWithTag("image-1"));
                products(root, requests, 1);
                tap(root, "change");
                image(root, "state-image", "/second.svg", "State image", 40, 20);
                tap(root, "refresh");
                products(root, requests, 2);
                image(root, "state-image", "/second.svg", "State image", 40, 20);
            }
            frames(2);
            assertEquals(0, sockets.get());
            assertTrue(requests.isEmpty());
        } finally {
            activity.pause().stop().destroy();
        }
    }
}
