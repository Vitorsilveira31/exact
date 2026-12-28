package dev.exact.c23;

import android.graphics.Rect;
import android.view.View;
import android.view.ViewGroup;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35, qualifiers = "xhdpi")
public final class LogicalBoxFixture {
    private static void bounds(ViewGroup root, String tag, int x, int y, int width, int height) {
        View view = root.findViewWithTag(tag);
        assertNotNull(tag, view);
        Rect rect = new Rect();
        view.getDrawingRect(rect);
        root.offsetDescendantRectToMyCoords(view, rect);
        assertEquals(tag, new Rect(dp(root, x), dp(root, y), dp(root, x + width), dp(root, y + height)), rect);
    }

    // All six rectangles from layout_env_1245/inline_sides.rs.
    private static void directions(ViewGroup root) {
        for (int step = 0; step < 3; step++) {
            if (step != 0) tap(root, "toggle");
            resize(root, 200, 160);
            boolean flip = step == 1;
            bounds(root, "outer", flip ? 3 : 7, 0, 190, 10);
            bounds(root, "content", flip ? 7 : 19, 0, 174, 10);
            bounds(root, "inner", flip ? 2 : 9, 10, flip ? 192 : 186, 10);
            bounds(root, "nested", flip ? 18 : 17, 10, flip ? 168 : 162, 10);
            bounds(root, "start", flip ? 20 : 164, 20, 16, 8);
            bounds(root, "end", flip ? 8 : 176, 30, 16, 8);
        }
        // Change just the containing block. The 10% inset must be recomputed
        // without a new viewport event or a Contract state change.
        ViewGroup layer = (ViewGroup)root.findViewWithTag("start").getParent();
        resize(layer, 150, 20);
        bounds(layer, "start", 119, 0, 16, 8);
        bounds(layer, "end", 126, 10, 16, 8);
    }

    private static void inline(View view, int left, int right, int before, int after) {
        assertNotNull(view);
        assertEquals(dp(view, left), view.getPaddingLeft());
        assertEquals(dp(view, right), view.getPaddingRight());
        var margins = (ViewGroup.MarginLayoutParams)view.getLayoutParams();
        assertEquals(dp(view, before), margins.leftMargin);
        assertEquals(dp(view, after), margins.rightMargin);
    }

    @Test public void logicalSpacing() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            ViewGroup page = (ViewGroup)content.getChildAt(0);
            ViewGroup root = (ViewGroup)page.getChildAt(0);
            resize(page, 200, 160);
            switch (System.getProperty("contract")) {
                case "logical-box-inline":
                    directions(root);
                    return;
                case "logical-box-class":
                    inline(root.findViewWithTag("a"), 8, 2, 8, 16);
                    inline(root.findViewWithTag("b"), 8, 12, 0, 0);
                    return;
                case "logical-box-fallback":
                    inline(root, 12, 12, 0, 0);
                    inline(root.findViewWithTag("side"), 4, 0, 0, -2);
                    assertTrue(displayed(root, "Swap").performClick());
                    resize(page, 200, 160);
                    inline(root.findViewWithTag("side"), 0, 4, -2, 0);
                    return;
                case "logical-box-original":
                case "logical-box-live":
                    inline(root, 12, 12, 0, 0);
                    assertEquals(dp(root, 8), root.getPaddingTop());
                    assertEquals(dp(root, 8), root.getPaddingBottom());
                    var margins = (ViewGroup.MarginLayoutParams)root.getLayoutParams();
                    assertEquals(dp(root, 20), margins.topMargin);
                    assertEquals(dp(root, 20), margins.bottomMargin);
                    if ("logical-box-live".equals(System.getProperty("contract"))) {
                        inline(root.findViewWithTag("row"), 16, 4, 8, 4);
                        assertTrue(displayed(root, "Grow").performClick());
                        resize(page, 200, 160);
                        inline(root, 16, 16, 0, 0);
                    }
                    return;
                default:
                    fail(System.getProperty("contract"));
            }
        } finally {
            activity.pause().stop().destroy();
        }
    }
}
