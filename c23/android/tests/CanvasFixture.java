package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.view.View;
import android.widget.ImageView;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class CanvasFixture {
    private static void layout(View root) {
        resize((View)root.getParent(), 488, 896);
    }

    private static void press(View root, String id) {
        tap(root, id);
        layout(root);
    }

    private static CanvasGallery.Tile tile(View root, String id) {
        CanvasGallery.Tile tile = root.findViewWithTag(id);
        assertNotNull(id, tile);
        assertTrue(id, tile.isShown());
        assertTrue(id, tile.getHeight() == dp(root, 100));
        assertNotNull(id, tile.bitmap);
        return tile;
    }

    private static int color(View root, String name, int x, int y) {
        CanvasGallery.Tile tile = tile(root, "fx-" + name);
        return tile.bitmap.getPixel(Math.round(x * tile.scale), Math.round(y * tile.scale));
    }

    private static void page(View root, int n, String names) {
        press(root, "page-" + n);
        for (String name : names.split(" ")) {
            CanvasGallery.Tile tile = tile(root, "fx-" + name);
            assertEquals(name, tile.surface);
            Bitmap b = tile.bitmap;
            int count = 0;
            for (int y = 0; y < b.getHeight(); y += 2)
                for (int x = 0; x < b.getWidth(); x += 2)
                    if (Color.alpha(b.getPixel(x, y)) > 0) count++;
            assertTrue(name + " empty", count > 25);
            render(tile);
        }
    }

    private static void capture(View root, String id, String file, int width, int step) {
        press(root, "capture-" + id);
        assertEquals(0, Native.captureToken());
        boolean blank = file.equals("blank.png"), jpg = file.endsWith(".jpg");
        String record = label(root, "captured");
        assertTrue(record, record.startsWith("app:/tmp/" + file + " " + dp(root, width) + "x" + dp(root, 100) + " @"));
        assertTrue(record, record.endsWith(jpg ? " image/jpeg" : " image/png"));
        byte[] bytes = ((Main)root.getContext()).gallery.encoded;
        assertNotNull(bytes);
        assertEquals(jpg ? 0xff : 0x89, bytes[0] & 255);
        assertEquals(jpg ? 0xd8 : 0x50, bytes[1] & 255);
        Bitmap decoded = BitmapFactory.decodeByteArray(bytes, 0, bytes.length);
        assertNotNull(decoded);
        CanvasGallery.Tile source = tile(root, blank ? "cap-blank" : "cap-annotate");
        if (!blank) assertEquals(step, source.last);
        if (!jpg) assertTrue(file, decoded.sameAs(source.bitmap));
        assertEquals(dp(root, width), decoded.getWidth());
        assertEquals(dp(root, 100), decoded.getHeight());
        ImageView preview = root.findViewWithTag("cap-file");
        assertNotNull(preview.getDrawable());
        assertEquals(source.getWidth(), preview.getWidth());
        int band = render(preview).getPixel(dp(root, 80), dp(root, 96));
        if (blank) assertEquals(0, Color.alpha(band));
        else assertEquals("Latest step in preview", step % 2 == 1, Color.red(band) > Color.blue(band));
    }

    static void exercise(View root) {
        layout(root);
        assertEquals(3, Native.faceCount());
        page(root, 1, "arc caps dash arcto roundrect ellipse transform kept");
        assertEquals(0xffef4444, color(root, "arc", 40, 65));
        assertEquals(0xff2563eb, color(root, "arc", 102, 39));
        assertEquals(0, color(root, "ellipse", 110, 52));
        CanvasGallery.Tile arc = tile(root, "fx-arc");
        Bitmap backing = arc.bitmap;
        assertEquals(Color.WHITE, render(arc).getPixel(0, 0));
        press(root, "backdrop");
        assertSame(backing, arc.bitmap);
        assertEquals(Color.BLACK, render(arc).getPixel(0, 0));
        press(root, "backdrop");
        page(root, 2, "linear radial alpha composite clip clear bitmap");
        assertEquals(40, tile(root, "fx-bitmap").bitmap.getWidth());
        assertEquals(25, tile(root, "fx-bitmap").bitmap.getHeight());
        assertEquals(0, color(root, "clear", 45, 50));
        assertEquals(0xff0ea5e9, color(root, "clip", 38, 52));
        assertEquals(0, color(root, "clip", 112, 52));
        page(root, 3, "accumulate stack reset throws resize");
        assertEquals(dp(root, 90), tile(root, "fx-resize").getWidth());
        int dot = color(root, "accumulate", 20, 50);
        assertNotEquals(0, dot);
        press(root, "step");
        assertEquals(dot, color(root, "accumulate", 20, 50));
        assertNotEquals(0, color(root, "accumulate", 48, 50));
        assertEquals(0xffef4444, color(root, "stack", 70, 45));
        assertEquals(0, color(root, "reset", 42, 46));
        assertEquals(0xff16a34a, color(root, "reset", 85, 46));
        assertEquals(0xff0f172a, color(root, "throws", 36, 45));
        assertEquals(0, color(root, "throws", 36, 74));
        assertEquals(dp(root, 110), tile(root, "fx-resize").getWidth());
        assertEquals(Color.BLACK, color(root, "resize", 24, 8));
        press(root, "step");
        assertEquals(Color.BLACK, color(root, "stack", 36, 62));
        assertEquals(0xff2563eb, color(root, "reset", 42, 46));
        page(root, 4, "textalign baseline textstyle textmeasure textrtl");
        page(root, 5, "image pattern conic path2d shadow extent pixels");
        assertEquals(0, color(root, "path2d", 110, 50));
        assertEquals(128, Color.alpha(color(root, "pixels", 45, 36)));
        press(root, "page-6");
        capture(root, "annotate", "annotate-2.png", 150, 2);
        capture(root, "blank", "blank.png", 150, 2);
        capture(root, "jpeg", "annotate-2.jpg", 150, 2);
        capture(root, "turn", "turn-2.png", 150, 3);
        capture(root, "resize", "turn-3.png", 160, 4);
        capture(root, "rust", "rust-4.png", 170, 5);
        capture(root, "rust-jpeg", "rust-5.jpg", 170, 6);
        byte[] bytes = ((Main)root.getContext()).gallery.encoded;
        for (String action : new String[]{"refused", "rust-refused", "missing"}) {
            press(root, "capture-" + action);
            String record = label(root, "captured");
            assertTrue(record, record.startsWith(action.equals("missing") ? "NotFoundError" : "NotAllowedError"));
            assertNull(root.findViewWithTag("cap-file"));
            assertSame(bytes, ((Main)root.getContext()).gallery.encoded);
            assertEquals(0, Native.captureToken());
        }
    }
}
