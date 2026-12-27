package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.drawable.GradientDrawable;
import android.view.MotionEvent;
import android.view.View;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class Flow {
    private static void prose(TextFlow view, boolean complete) {
        assertTrue(view.runs.size() > 2);
        String text = view.getText().toString();
        TextFlow.Run last = null;
        for (var run : view.runs) {
            assertTrue(run.x >= 0 && run.right <= view.getWidth() + .1);
            float width = view.getPaint().measureText(text, run.start, run.end);
            assertTrue("Word outside fragment", width <= run.right - run.x + 1);
            if (last != null) assertTrue(last.end <= run.start);
            last = run;
        }
        if (complete) assertEquals(text.length(), last.end);
        Bitmap bitmap = render(view);
        boolean ink = false;
        for (int y = 0; y < bitmap.getHeight() && !ink; y++) {
            for (int x = 0; x < bitmap.getWidth(); x++) {
                if (bitmap.getPixel(x, y) == view.getCurrentTextColor()) { ink = true; break; }
            }
        }
        assertTrue("Expected text pixels", ink);
    }

    static void exercise(View root) {
        View page = (View) root.getParent();
        resize(page, 960, 900);
        TextFlow drag = root.findViewWithTag("drag-prose");
        assertEquals("Prose layout width " + drag.getLayoutParams().width, dp(root, 656), drag.getWidth());
        assertEquals(dp(root, 480), drag.getHeight());
        prose(drag, false);
        View orb = root.findViewWithTag("orb-1");
        assertEquals(dp(root, 140), orb.getLeft());
        assertEquals(dp(root, 52), orb.getTop());
        boolean split = false;
        for (var run : drag.runs) if (run.x >= dp(root, 240) && run.y < dp(root, 148)) split = true;
        assertTrue(split);
        touch(orb, MotionEvent.ACTION_DOWN, 10, 10);
        touch(orb, MotionEvent.ACTION_MOVE, 40, 5);
        touch(orb, MotionEvent.ACTION_UP, 40, 5);
        resize(page, 960, 900);
        assertEquals(dp(root, 170), orb.getLeft());
        assertEquals(dp(root, 47), orb.getTop());
        tap(root, "appearance");
        assertEquals(0xff172324, ((GradientDrawable) root.getBackground()).getColor().getDefaultColor());
        assertEquals(0xffd5ddd3, drag.getCurrentTextColor());
        tap(root, "appearance");
        tap(root, "scene-orbs");
        resize(page, 960, 900);
        View drift = root.findViewWithTag("drift-1");
        int start = drift.getLeft();
        assertNotNull(root.findViewWithTag("drift-6"));
        assertNull(root.findViewWithTag("drift-7"));
        frames(16);
        resize(page, 960, 900);
        assertNotEquals(start, drift.getLeft());
        tap(root, "scene-dancer");
        resize(page, 960, 900);
        assertNotNull(root.findViewWithTag("dancer-upper-arm-left"));
        assertNotNull(root.findViewWithTag("dancer-skirt"));
        prose(root.findViewWithTag("dancer-prose"), false);
        tap(root, "scene-ball");
        tap(root, "pause");
        resize(page, 960, 900);
        View ball = root.findViewWithTag("ball");
        int x = ball.getLeft();
        frames(10);
        resize(page, 960, 900);
        assertEquals(x, ball.getLeft());
        tap(root, "pause");
        frames(10);
        resize(page, 960, 900);
        assertNotEquals(x, ball.getLeft());
        tap(root, "scene-polygon");
        resize(page, 960, 900);
        prose(root.findViewWithTag("polygon-prose"), false);
        View triangle = root.findViewWithTag("triangle");
        Bitmap pixels = render(triangle);
        assertEquals(0, pixels.getPixel(dp(root, 160), dp(root, 5)));
        assertEquals(0xff648f83, pixels.getPixel(dp(root, 30), dp(root, 100)));
        tap(root, "scene-editorial");
        resize(page, 960, 900);
        TextFlow right = root.findViewWithTag("editorial-right");
        assertEquals(dp(root, 344), right.getLeft());
        prose(right, false);
        resize(page, 390, 844);
        assertEquals(dp(root, 326), right.getWidth());
        assertEquals(dp(root, 542), right.getTop());
        tap(root, "scene-article");
        resize(page, 390, 844);
        TextFlow lede = root.findViewWithTag("article-lede"), second = root.findViewWithTag("article-second");
        TextFlow third = root.findViewWithTag("article-third");
        prose(lede, true);
        prose(second, true);
        prose(third, true);
        assertTrue(lede.runs.get(0).x >= dp(root, 52));
        assertEquals(dp(root, 14), second.getTop() - lede.getBottom());
        assertEquals(dp(root, 14), third.getTop() - second.getBottom());
        int originalHeight = root.findViewWithTag("article").getHeight();
        tap(root, "type-size");
        resize(page, 390, 844);
        prose(second, true);
        assertTrue(root.findViewWithTag("article").getHeight() > originalHeight);
        assertEquals(18.975f * root.getResources().getDisplayMetrics().density, second.getTextSize(), .1);
    }
}
