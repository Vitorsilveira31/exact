package dev.exact.c23;

import android.view.View;
import android.widget.TextView;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class Carousel {
    private static int cardOffset(int card) {
        int[] widths = {96, 120, 160, 120, 200};
        int result = 0;
        for (int i = 0; i < card; i++) result += widths[i % widths.length] + 8;
        return result;
    }

    private static int postOffset(int post) {
        int result = 0;
        for (int i = 0; i < post; i++) result += i % 5 == 0 ? 173 : i % 7 == 0 ? 341 : 81;
        return result;
    }

    private static void card(Lists strip, String prefix, int index) {
        TextView label = strip.findViewWithTag(prefix + index);
        assertNotNull(prefix + index, label);
        assertEquals("Card " + index, label.getText());
        assertEquals(0xffffffff, label.getCurrentTextColor());
        assertEquals(dp(strip, cardOffset(index)), label.getLeft());
        assertEquals(dp(strip, cardOffset(index + 1) - cardOffset(index) - 8), label.getWidth());
        assertEquals(dp(strip, 116), label.getHeight());
    }

    static void exercise(View root) {
        View page = (View) root.getParent();
        resize(page, 420, 900);
        Lists strip = root.findViewWithTag("strip");
        assertEquals(dp(root, 132), strip.getHeight());
        assertEquals(dp(root, 3680000), strip.rows.getWidth());
        assertTrue(strip.rows.getChildCount() < 8);
        card(strip, "card-", 0);
        card(strip, "card-", 2);
        assertNull(root.findViewWithTag("card-679"));
        tap(root, "far");
        resize(page, 420, 900);
        assertEquals(dp(root, 100000), strip.port.getScrollX());
        assertNull(root.findViewWithTag("card-0"));
        card(strip, "card-", 679);
        strip.port.scrollTo(dp(root, 3680000), 0);
        card(strip, "card-", 24999);
        tap(root, "feed-top");
        resize(page, 420, 900);
        card(strip, "card-", 24999);
        tap(root, "eager");
        resize(page, 420, 900);
        Lists eager = root.findViewWithTag("strip");
        assertNotSame(strip, eager);
        assertEquals(2000, eager.rows.getChildCount());
        assertEquals(dp(root, 294400), eager.rows.getWidth());
        card(eager, "card-", 679);
        card(eager, "card-", 1999);
        tap(root, "eager");
        tap(root, "feed-page");
        resize(page, 420, 900);
        Lists feed = root.findViewWithTag("feed");
        assertTrue("feed height " + feed.getHeight() + ", children " + feed.rows.getChildCount(),
                feed.getHeight() < page.getHeight() && feed.rows.getChildCount() < 12);
        assertEquals(dp(root, postOffset(200)), feed.rows.getHeight());
        Lists inner = root.findViewWithTag("strip-0");
        card(inner, "card-0-", 0);
        inner.port.scrollTo(dp(root, cardOffset(199)), 0);
        card(inner, "card-0-", 199);
        feed.port.scrollTo(0, dp(root, postOffset(7)));
        Lists inbox = root.findViewWithTag("inbox-7");
        assertNotNull(inbox);
        assertEquals(dp(root, 8352), inbox.rows.getHeight());
        inbox.port.scrollTo(0, dp(root, 8352));
        assertEquals("Card 119", label(root, "msg-7-119"));
        assertEquals(dp(root, 100), inbox.findViewWithTag("msg-7-119").getHeight());
        tap(root, "feed-far");
        resize(page, 420, 900);
        assertEquals(dp(root, 6000), feed.port.getScrollY());
        assertNull(root.findViewWithTag("post-7"));
        feed.port.scrollTo(0, dp(root, postOffset(35)));
        Lists nested = root.findViewWithTag("strip-35");
        card(nested, "card-35-", 0);
        tap(root, "feed-top");
        resize(page, 420, 900);
        assertEquals(0, feed.port.getScrollY());
        card(root.findViewWithTag("strip-0"), "card-0-", 199);
    }
}
