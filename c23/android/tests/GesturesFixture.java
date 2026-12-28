package dev.exact.c23;

import android.os.SystemClock;
import android.view.View;

import static android.view.MotionEvent.*;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class GesturesFixture {
    private static void drag(View view, int dx, int dy) {
        touch(view, ACTION_DOWN, 12, 12);
        touch(view, ACTION_MOVE, 12 + dx, 12 + dy);
        touch(view, ACTION_UP, 12 + dx, 12 + dy);
    }

    private static void settle(View root) {
        frames(32);
        resize((View)root.getParent(), 402, 920);
    }

    static void exercise(View root) {
        settle(root);
        View swipe = root.findViewWithTag("swipe-card");
        assertEquals("Swipes: 0 (none)", label(root, "swipe-subtitle"));
        drag(swipe, 52, 0);
        assertEquals("Swipes: 0 (none)", label(root, "swipe-subtitle"));
        settle(root);
        touch(swipe, ACTION_DOWN, 24, 10);
        touch(swipe, ACTION_MOVE, 188, 10);
        assertEquals(dp(root, 84), swipe.getTranslationX(), 1);
        touch(swipe, ACTION_UP, 188, 10);
        assertEquals("Swipes: 1 (right)", label(root, "swipe-subtitle"));
        settle(root);
        assertEquals(dp(root, 110), swipe.getTranslationX(), 1);
        drag(swipe, -110, 0);
        settle(root);
        assertEquals(0, swipe.getTranslationX(), 1);
        assertEquals("Swipes: 1 (right)", label(root, "swipe-subtitle"));
        // Past the knee (64) but short of the committed position (110).
        drag(swipe, -90, 0);
        assertEquals("Swipes: 2 (left)", label(root, "swipe-subtitle"));
        settle(root);
        assertEquals(dp(root, -110), swipe.getTranslationX(), 1);

        View row = root.findViewWithTag("swipe-row-Row A");
        drag(row, 130, 0);
        assertNotNull(root.findViewWithTag("swipe-row-Row A"));
        settle(root);
        drag(row, -162, 0);
        assertNull(root.findViewWithTag("swipe-row-Row A"));
        assertNotNull(root.findViewWithTag("swipe-row-Row B"));

        View photo = root.findViewWithTag("photo-card");
        drag(photo, 46, 0);
        assertEquals("Photo commits: 1", label(root, "photo-subtitle"));
        settle(root);
        assertEquals(0, photo.getTranslationX(), 1);
        // The first move past touch slop establishes the Android pan origin.
        touch(photo, ACTION_DOWN, 12, 12);
        touch(photo, ACTION_MOVE, 44, 12);
        assertEquals(0, photo.getTranslationX(), 1);
        touch(photo, ACTION_MOVE, 172, 12);
        touch(photo, ACTION_UP, 172, 12);
        assertEquals("Photo commits: 2", label(root, "photo-subtitle"));
        settle(root);
        assertEquals(dp(root, 128), photo.getTranslationX(), 1);
        drag(photo, 0, 0);
        drag(photo, 0, 0);
        settle(root);
        assertEquals(0, photo.getTranslationX(), 1);

        long time = SystemClock.uptimeMillis();
        int second = 1 << ACTION_POINTER_INDEX_SHIFT;
        MeterFixture.touch(photo, time, ACTION_DOWN, 0);
        MeterFixture.touch(photo, time, ACTION_POINTER_DOWN | second, 28);
        MeterFixture.touch(photo, time, ACTION_MOVE, 112);
        MeterFixture.touch(photo, time, ACTION_POINTER_UP | second, 112);
        MeterFixture.touch(photo, time, ACTION_UP, 0);
        assertEquals("Photo commits: 3", label(root, "photo-subtitle"));
        settle(root);
        assertEquals(3, photo.getScaleX(), .01);
        tap(root, "reset-photo");
        settle(root);
        assertEquals(1, photo.getScaleX(), .01);

        View hold = root.findViewWithTag("hold-drag-card");
        drag(hold, 120, 0);
        touch(hold, ACTION_DOWN, 10, 10);
        frames(18);
        assertEquals("Holds: 0 · Drops: 0", label(root, "hold-subtitle"));
        touch(hold, ACTION_CANCEL, 10, 10);
        frames(6);
        assertEquals("Holds: 0 · Drops: 0", label(root, "hold-subtitle"));
        touch(hold, ACTION_DOWN, 10, 10);
        frames(26);
        assertEquals("Holds: 1 · Drops: 0", label(root, "hold-subtitle"));
        touch(hold, ACTION_MOVE, 140, 10);
        touch(hold, ACTION_UP, 140, 10);
        assertEquals("Holds: 1 · Drops: 1", label(root, "hold-subtitle"));

        View drawer = root.findViewWithTag("height-drawer");
        assertEquals(dp(root, 64), drawer.getHeight());
        drag(drawer, 0, -90);
        assertEquals("Drawer: 124px", label(root, "drawer-subtitle"));
        settle(root);
        assertEquals(dp(root, 124), drawer.getHeight());
        tap(root, "toggle-drawer");
        settle(root);
        assertEquals(dp(root, 64), drawer.getHeight());

        View sheet = root.findViewWithTag("detent-sheet");
        drag(sheet, 0, -260);
        assertEquals("Detent: -220px", label(root, "detent-subtitle"));
        settle(root);
        assertEquals(-dp(root, 220), sheet.getTranslationY(), 1);
        tap(root, "close-sheet");
        settle(root);
        assertEquals(0, sheet.getTranslationY(), 1);
        View inner = root.findViewWithTag("sheet-scroll");
        drag(inner, 0, -110);
        settle(root);
        assertEquals(-dp(root, 110), sheet.getTranslationY(), 1);
        assertEquals(0, inner.getScrollY());
        drag(inner, 0, -164);
        settle(root);
        assertEquals(-dp(root, 220), sheet.getTranslationY(), 1);
        assertTrue(inner.getScrollY() > 0);
        drag(inner, 0, 290);
        settle(root);
        assertEquals(0, inner.getScrollY());
        assertEquals(0, sheet.getTranslationY(), 1);

        tap(root, "tab-reorder");
        settle(root);
        View grip = root.findViewWithTag("single-grip-t1");
        assertNotNull(grip);
        assertEquals(dp(root, 210), root.findViewWithTag("single-list").getHeight());
        drag(grip, 120, 0);
        assertEquals("Drops: 0 · none", label(root, "reorder-status"));
        drag(grip, 0, 110);
        assertEquals("Drops: 1 · t1->t4", label(root, "reorder-status"));
        assertEquals("1. Single List (t2, t3, t1, t4)", label(root, "single-summary"));
        settle(root);
        assertTrue(root.findViewWithTag("single-row-t1").getTop() > root.findViewWithTag("single-row-t2").getTop());
        View from = root.findViewWithTag("board-grip-c1"), to = root.findViewWithTag("col-done");
        int[] start = new int[2], end = new int[2];
        from.getLocationOnScreen(start);
        to.getLocationOnScreen(end);
        float density = root.getResources().getDisplayMetrics().density;
        drag(from, Math.round((end[0] - start[0] + to.getWidth() / 2f) / density) - 12,
                Math.round((end[1] - start[1] + to.getHeight() * .3f) / density) - 12);
        assertEquals("Drops: 2 · c1:col-todo->col-done@end", label(root, "reorder-status"));
        assertEquals("Done (1)", label(root, "col-done-head"));
        assertEquals("To Do (2)", label(root, "col-todo-head"));
        settle(root);
        root.findViewWithTag("board-row-c1").getLocationOnScreen(start);
        assertTrue(start[0] >= end[0]);
        tap(root, "reset-reorder");
        assertEquals("Drops: 0 · none", label(root, "reorder-status"));
        assertEquals("Done (0)", label(root, "col-done-head"));
        tap(root, "tab-gestures");
        settle(root);
        assertEquals(0, root.findViewWithTag("swipe-card").getTranslationX(), 1);
        assertEquals("Swipes: 2 (left) · Rows: 2 · Holds: 1 · Drops: 1", label(root, "gesture-status"));
    }
}
