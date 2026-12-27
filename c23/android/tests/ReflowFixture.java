package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.drawable.GradientDrawable;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ScrollView;
import android.widget.TextView;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

// Drive apps/reflow/app.test.contract and the two drags in its README.
final class ReflowFixture {
    private static void layout(View root) {
        resize((View)root.getParent(), 1000, 900);
    }

    private static void press(View root, String id) {
        tap(root, id);
        layout(root);
    }

    private static View visible(View root, String id) {
        View view = root.findViewWithTag(id);
        assertNotNull(id, view);
        assertTrue(id + " " + view.getWidth() + " x " + view.getHeight(),
                view.isShown() && view.getWidth() > 0 && view.getHeight() > 0);
        return view;
    }

    private static TextFlow flow(View root, String id) {
        TextFlow flow = (TextFlow)visible(root, id);
        assertTrue(id, flow.runs.size() > 2);
        for (TextFlow.Run run : flow.runs) {
            assertTrue(id, run.x >= 0 && run.right <= flow.getWidth() + .01f);
            assertTrue(id, run.y >= 0 && run.y < flow.getHeight());
        }
        return flow;
    }

    private static void drag(View view, int dx, int dy) {
        touch(view, MotionEvent.ACTION_DOWN, 5, 8);
        touch(view, MotionEvent.ACTION_MOVE, 5 + dx, 8 + dy);
        touch(view, MotionEvent.ACTION_UP, 5 + dx, 8 + dy);
    }

    private static String title(View root, String id) {
        ViewGroup card = (ViewGroup)visible(root, id);
        return ((TextView)card.getChildAt(0)).getText().toString();
    }

    private static String rows(View root) {
        StringBuilder text = new StringBuilder();
        for (int i = 0; i < 32; i++) {
            View row = visible(root, "row-" + i);
            assertEquals(dp(root, 13), row.getHeight());
            text.append(((TextView)row).getText()).append('\n');
        }
        return text.toString();
    }

    static void exercise(View root) {
        layout(root);
        visible(root, "reflow");
        TextFlow paragraph = flow(root, "balls-prose");
        assertEquals(dp(root, 440), paragraph.getHeight());
        assertEquals(dp(root, 920), paragraph.getWidth());
        boolean split = false;
        for (var run : paragraph.runs) if (run.x > 0) split = true;
        assertTrue(split);
        View ball = visible(root, "ball-1");
        visible(root, "ball-2");
        visible(root, "ball-3");
        int initial = ball.getLeft();
        frames(10);
        layout(root);
        assertNotEquals(initial, ball.getLeft());
        press(root, "pause");
        int paused = ball.getLeft();
        frames(6);
        layout(root);
        assertEquals(paused, ball.getLeft());
        press(root, "appearance");
        assertEquals(0xff1c1814, ((GradientDrawable)root.getBackground()).getColor().getDefaultColor());
        assertEquals(0xffe9e2d3, paragraph.getCurrentTextColor());
        press(root, "appearance");
        press(root, "scene-dragon");
        flow(root, "dragon-prose");
        View dragon = visible(root, "dragon");
        int left = dragon.getLeft(), top = dragon.getTop();
        Bitmap bitmap = render(dragon);
        assertEquals(0, bitmap.getPixel(0, 0));
        assertEquals(0xfff2c14e, bitmap.getPixel(dp(root, 54), dp(root, 94)));
        drag(dragon, -160, 120);
        layout(root);
        assertEquals(left - dp(root, 160), dragon.getLeft());
        assertEquals(top + dp(root, 120), dragon.getTop());
        resize((View)root.getParent(), 390, 844);
        assertEquals(dp(root, 1500), visible(root, "dragon-prose").getHeight());
        press(root, "scene-masonry");
        visible(root, "masonry");
        String first = title(root, "card-0");
        for (int i = 0; i < 36; i++) {
            ViewGroup card = (ViewGroup)visible(root, "card-" + i);
            assertEquals(5, card.getChildCount());
            assertTrue(((TextView)card.getChildAt(4)).getText().toString().contains("px predicted"));
            assertTrue(card.getHeight() > dp(root, 100));
        }
        assertNull(root.findViewWithTag("card-36"));
        press(root, "shuffle");
        assertNotEquals(first, title(root, "card-0"));
        press(root, "scene-magazine");
        TextFlow article = flow(root, "mag-0");
        int pageWidth = visible(root, "magazine-page").getWidth();
        visible(root, "mag-2");
        drag(visible(root, "magazine-handle"), -300, 0);
        layout(root);
        assertEquals(pageWidth - dp(root, 300), visible(root, "magazine-page").getWidth());
        assertNull(root.findViewWithTag("mag-2"));
        drag(visible(root, "magazine-handle"), -240, 0);
        layout(root);
        assertNull(root.findViewWithTag("mag-1"));
        assertEquals(dp(root, 1440), article.getHeight());
        press(root, "scene-ascii");
        visible(root, "ascii-art");
        String measured = rows(root);
        press(root, "ascii-naive");
        assertNotEquals(measured, rows(root));
        press(root, "ascii-measured");
        assertEquals(measured, rows(root));
        press(root, "pause");
        frames(18);
        layout(root);
        assertNotEquals(measured, rows(root));
        press(root, "scene-wall");
        ScrollView port = (ScrollView)visible(root, "wall-scroll");
        Reflow.Deck wall = (Reflow.Deck)visible(root, "wall");
        assertTrue(wall.getHeight() > dp(root, 50000));
        assertTrue(wall.cards.getChildCount() > 0 && wall.cards.getChildCount() < 80);
        title(root, "wall-0");
        assertNull(root.findViewWithTag("wall-1199"));
        port.scrollTo(0, wall.getHeight());
        layout(root);
        assertNull(root.findViewWithTag("wall-0"));
        title(root, "wall-1199");
        port.scrollTo(0, 0);
        layout(root);
        visible(root, "wall-0");
        press(root, "scene-spread");
        visible(root, "spread-body");
        flow(root, "spread-0");
        flow(root, "spread-1");
        visible(root, "spread-quote");
        flow(root, "spread-quote-text");
        View disc = visible(root, "spread-disc");
        Bitmap colors = render(disc);
        assertEquals(0xfff2c14e, colors.getPixel(colors.getWidth() / 2, colors.getHeight() / 2));
        resize((View)root.getParent(), 390, 844);
        assertNull(root.findViewWithTag("spread-1"));
        flow(root, "spread-0");
        flow(root, "spread-quote-text");
    }
}
