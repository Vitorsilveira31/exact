package dev.exact.c23;

import android.graphics.Bitmap;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class MeterFixture {
    private static void fill(View view, double width) {
        Bitmap b = render(view);
        int edge = (int)Math.round(width * b.getWidth());
        for (int x = 0; x < b.getWidth(); x++) {
            if (Math.abs(x - edge) <= 1) continue;
            assertEquals(x < edge ? 0xff28b45a : 0xffcccccc, b.getPixel(x, b.getHeight() / 2));
        }
    }

    private static void touch(View view, long start, int action, int distance) {
        int count = distance == 0 ? 1 : 2;
        MotionEvent.PointerCoords[] coordinates = new MotionEvent.PointerCoords[count];
        MotionEvent.PointerProperties[] properties = new MotionEvent.PointerProperties[count];
        for (int p = 0; p < count; p++) {
            coordinates[p] = new MotionEvent.PointerCoords();
            coordinates[p].x = dp(view, 8 + distance * p);
            coordinates[p].y = dp(view, 24);
            properties[p] = new MotionEvent.PointerProperties();
            properties[p].id = p;
            properties[p].toolType = MotionEvent.TOOL_TYPE_FINGER;
        }
        MotionEvent e = MotionEvent.obtain(start, SystemClock.uptimeMillis(), action, count,
                properties, coordinates, 0, 0, 1, 1, 0, 0, InputDevice.SOURCE_TOUCHSCREEN, 0);
        try {
            assertTrue(view.dispatchTouchEvent(e));
        } finally {
            e.recycle();
        }
    }

    static void exercise(View root) {
        resize((View)root.getParent(), 402, 920);
        Surfaces.Meter meter = root.findViewWithTag("meter");
        assertEquals(dp(root, 354), meter.getWidth());
        assertEquals(dp(root, 48), meter.getHeight());
        assertEquals("Input level", meter.getContentDescription());
        assertEquals("40 percent", meter.getStateDescription());
        assertEquals("Level 0.4", label(root, "level"));
        assertEquals("Zoom 1", label(root, "zoom"));
        fill(meter, .4);
        tap(root, "low");
        assertEquals("Level 0.25", label(root, "level"));
        fill(meter, .25);
        long start = SystemClock.uptimeMillis();
        touch(meter, start, MotionEvent.ACTION_DOWN, 0);
        assertEquals("Taps 1", label(root, "taps"));
        int second = 1 << MotionEvent.ACTION_POINTER_INDEX_SHIFT;
        touch(meter, start, MotionEvent.ACTION_POINTER_DOWN | second, 32);
        for (int distance : new int[]{48, 72, 108}) touch(meter, start, MotionEvent.ACTION_MOVE, distance);
        assertEquals("Zoom 3.4", label(root, "zoom"));
        assertEquals("25 percent", meter.getStateDescription());
        fill(meter, .84375);
        tap(root, "high");
        assertEquals("Level 0.75", label(root, "level"));
        assertEquals("75 percent", meter.getStateDescription());
        fill(meter, 1);
        touch(meter, start, MotionEvent.ACTION_MOVE, 324);
        assertEquals("Zoom 8", label(root, "zoom"));
        touch(meter, start, MotionEvent.ACTION_MOVE, 16);
        touch(meter, start, MotionEvent.ACTION_POINTER_UP | second, 16);
        touch(meter, start, MotionEvent.ACTION_UP, 0);
        assertEquals("Zoom 1", label(root, "zoom"));
        assertEquals("Taps 1", label(root, "taps"));
        fill(meter, .75);
        tap(root, "meter");
        assertEquals("Taps 2", label(root, "taps"));
        assertEquals("", label(root, "failure"));
        meter.failure("Surface unavailable");
        assertEquals("Surface unavailable", label(root, "failure"));
    }
}
