package dev.exact.c23;

import android.graphics.Bitmap;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class TerminalFixture {
    static int recent(Terminal.Screen pane) {
        String line = Native.decode(Native.terminalRow(pane.node, 19, 20));
        return Integer.parseInt(line.substring(line.lastIndexOf('#') + 1));
    }

    static void exercise(View root) {
        View page = (View)root.getParent();
        frames(9);
        resize(page, 900, 720);
        Terminal.Screen one = root.findViewWithTag("terminal-1");
        assertEquals("shell 1: 10000 lines", label(root, "title-1"));
        int width = one.getWidth();
        int n = recent(one);
        assertTrue(n >= 9999);
        Bitmap b = render(one);
        boolean glyph = false;
        for (int y = 0; y < b.getHeight() && !glyph; y++)
            for (int x = 0; x < b.getWidth(); x++)
                if (b.getPixel(x, y) != 0xff0d0d12) { glyph = true; break; }
        assertTrue(glyph);
        tap(root, "rest");
        frames(15);
        assertEquals(n, recent(one));
        touch(one, MotionEvent.ACTION_DOWN, 10, 10);
        touch(one, MotionEvent.ACTION_MOVE, 10, 160);
        touch(one, MotionEvent.ACTION_UP, 10, 160);
        assertTrue(recent(one) < n);
        tap(root, "newest");
        assertEquals(n, recent(one));

        long t = SystemClock.uptimeMillis();
        assertEquals(13, Native.terminalSize(one.node), 0.01);
        MeterFixture.touch(one, t, MotionEvent.ACTION_DOWN, 0);
        MeterFixture.touch(one, t, MotionEvent.ACTION_POINTER_DOWN | (1 << MotionEvent.ACTION_POINTER_INDEX_SHIFT), 28);
        MeterFixture.touch(one, t, MotionEvent.ACTION_MOVE, 56);
        MeterFixture.touch(one, t, MotionEvent.ACTION_UP, 0);
        assertEquals(26, Native.terminalSize(one.node), 0.01);

        tap(root, "lines");
        for (int i = 2; i <= 5; i++) tap(root, "open");
        frames(9);
        resize(page, 900, 720);
        assertEquals("Only four terminals can run at once.", label(root, "title-5"));
        Terminal.Screen fifth = root.findViewWithTag("terminal-5");
        assertEquals(-1, Native.terminalFrame(fifth.node));
        assertTrue(one.getWidth() > 0 && one.getWidth() < width);
        assertEquals(width, fifth.getWidth());
        tap(root, "close-1");
        frames(9);
        resize(page, 900, 720);
        assertNull(root.findViewWithTag("terminal-1"));
        for (int i = 2; i <= 5; i++)
            assertEquals("shell " + i + ": 10000 lines", label(root, "title-" + i));
        fifth = root.findViewWithTag("terminal-5");
        assertEquals(0, Native.terminalFrame(fifth.node));
        tap(root, "measure");
        int start = Native.terminalFrame(fifth.node);
        assertTrue(start > 0);
        frames(3);
        assertTrue(Native.terminalFrame(fifth.node) > start);
        assertEquals(200, Native.decode(Native.terminalRow(fifth.node,59,60)).length());
        resize(page, 900, 720);
        assertNotEquals(0xff0d0d12, render(fifth).getPixel(0,0));
        assertEquals(1, Native.terminalTick(fifth.node, SystemClock.uptimeMillis() + 60001));
        frames(2);
        assertEquals(0, Native.terminalFrame(fifth.node));
    }
}
