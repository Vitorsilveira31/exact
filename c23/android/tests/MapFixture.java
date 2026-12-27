package dev.exact.c23;

import android.graphics.Bitmap;
import android.os.Bundle;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.TimeUnit;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// A local bitmap replaces every tile. No external connection or key.
final class MapFixture implements MapView.Tiles {
    private static final int WATER = 0xffabd7e8;
    private final Set<String> requested = ConcurrentHashMap.newKeySet();

    @Override public Bitmap load(String url) {
        requested.add(url);
        Bitmap image = Bitmap.createBitmap(256, 256, Bitmap.Config.ARGB_8888);
        image.eraseColor(WATER);
        return image;
    }

    private void point(MapView map, int x, int y) {
        long t = android.os.SystemClock.uptimeMillis();
        for (int type : new int[]{MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP}) {
            MotionEvent e = MotionEvent.obtain(t, t, type, x, y, 0);
            assertTrue(map.dispatchTouchEvent(e));
            e.recycle();
        }
        frames(3);
    }

    void exercise(View root) throws Exception {
        View page = (View) root.getParent();
        resize(page, 600, 920);
        MapView map = root.findViewWithTag("map");
        assertNotNull(map);
        assertEquals(dp(root, 600), map.getWidth());
        assertTrue("map height " + map.getHeight(), map.getHeight() > dp(root, 520));
        assertEquals(4, map.getChildCount());
        assertEquals("No store selected", label(root, "selected"));
        assertEquals("Zoom: 15", label(root, "zoom"));
        String config = Native.decode(Native.mapConfig());
        assertTrue(config.contains("© OpenStreetMap contributors"));
        assertFalse(config.contains("apiKey"));
        long end = System.nanoTime() + TimeUnit.SECONDS.toNanos(15);
        boolean loaded = false;
        do {
            Bitmap surface = render(map);
            loaded = surface.getPixel(dp(map, 20), dp(map, 20)) == WATER;
            if (loaded) break;
            Thread.sleep(20);
            frames(2);
        } while (System.nanoTime() < end);
        assertTrue("tiles " + requested, loaded);
        assertTrue(requested.stream().anyMatch(url -> url.startsWith("https://tile.openstreetmap.org/15/")));
        View ferry = map.getChildAt(0), coit = map.getChildAt(1);
        assertEquals("Ferry Building", ferry.getContentDescription());
        assertEquals("Coit Tower", coit.getContentDescription());
        assertTrue(ferry.getLeft() > map.getWidth() / 2);
        assertTrue(coit.getBottom() < map.getHeight() / 2);
        tap(root, "pick-union");
        assertEquals("Selected: union", label(root, "selected"));
        assertTrue(map.getChildAt(2).isSelected());
        assertEquals("Pins selected on the map: 0", label(root, "picks"));
        resize(page, 600, 920);
        point(map, (ferry.getLeft() + ferry.getRight()) / 2, ferry.getBottom() - dp(map, 22));
        assertEquals("Selected: ferry", label(root, "selected"));
        assertEquals("Pins selected on the map: 1", label(root, "picks"));
        assertTrue(ferry.isSelected());
        point(map, (ferry.getLeft() + ferry.getRight()) / 2, ferry.getBottom() - dp(map, 22));
        assertEquals("Pins selected on the map: 1", label(root, "picks"));
        tap(root, "toggle-badges");
        resize(page, 600, 920);
        assertEquals("Coit Tower, $18", coit.getContentDescription());
        assertEquals("Dragon Gate, 4.9 ★", map.getChildAt(3).getContentDescription());
        point(map, (coit.getLeft() + coit.getRight()) / 2, (coit.getTop() + coit.getBottom()) / 2);
        assertEquals("Pins selected on the map: 2", label(root, "picks"));
        assertEquals("Selected: coit", label(root, "selected"));
        assertTrue(coit.isSelected());
        point(map, dp(map, 30), dp(map, 30));
        assertEquals("No store selected", label(root, "selected"));
        assertEquals("Pins selected on the map: 3", label(root, "picks"));

        resize(page, 600, 920);
        int before = coit.getLeft();
        Bundle camera = new Bundle();
        map.save(camera);
        touch(map, MotionEvent.ACTION_DOWN, 25, 50);
        touch(map, MotionEvent.ACTION_MOVE, 85, 55);
        touch(map, MotionEvent.ACTION_UP, 85, 55);
        resize(page, 600, 920);
        assertEquals(before + dp(map, 60), coit.getLeft(), 1.0);
        tap(root, "pick-ferry");
        resize(page, 600, 920);
        assertEquals(before + dp(map, 60), coit.getLeft(), 1.0);
        map.restore(camera);
        resize(page, 600, 920);
        assertEquals(before, coit.getLeft());
        int plus = KeyEvent.KEYCODE_PLUS, minus = KeyEvent.KEYCODE_MINUS;
        assertTrue(map.onKeyDown(plus, new KeyEvent(KeyEvent.ACTION_DOWN, plus)));
        assertEquals("Zoom: 16", label(root, "zoom"));
        assertTrue(map.onKeyDown(minus, new KeyEvent(KeyEvent.ACTION_DOWN, minus)));
        assertEquals("Zoom: 15", label(root, "zoom"));
        tap(root, "toggle-badges");
        assertEquals("Coit Tower", coit.getContentDescription());
    }
}
