package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Color;
import android.graphics.Paint;
import android.view.View;
import android.view.ViewGroup;
import android.widget.CompoundButton;
import android.widget.ProgressBar;
import android.widget.TextView;
import java.util.concurrent.BlockingQueue;

import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class ModernFixture {
    private static void layout(View root) {
        resize((View)root.getParent(), 402, 920);
    }

    private static View get(View root, String tag) {
        View v = root.findViewWithTag(tag);
        assertNotNull(tag, v);
        assertTrue(tag, v.isShown());
        return v;
    }

    private static TextView find(View view, String text) {
        if (view.getVisibility() != View.VISIBLE) return null;
        if (view instanceof TextView && text.contentEquals(((TextView)view).getText())) return (TextView)view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); i++) {
                TextView result = find(group.getChildAt(i), text);
                if (result != null) return result;
            }
        }
        return null;
    }

    static TextView displayed(View root, String text) {
        TextView v = find(root, text);
        assertNotNull(text, v);
        return v;
    }

    private static void click(View root, String text) {
        assertTrue(text, displayed(root, text).performClick());
        layout(root);
    }

    static void starter(View root) {
        layout(root);
        assertEquals("starter", root.getTag());
        assertEquals("starter", Main.testId(root));
        assertEquals("0 actions", label(root, "starter-count"));
        assertTrue(displayed(root, "A new workspace").isAccessibilityHeading());
        assertEquals("Add an action", get(root, "starter-icon").getContentDescription());
        int body = Math.round(android.util.TypedValue.applyDimension(android.util.TypedValue.COMPLEX_UNIT_SP,
                16, root.getResources().getDisplayMetrics()));
        assertEquals(body, get(root, "starter-icon").getHeight());
        assertEquals(body, get(root, "starter-icon").getWidth());
        TextView first = (TextView)get(root, "starter-primary");
        assertEquals(dp(root, 34), first.getHeight());
        assertEquals(0xff0f172a, first.getCurrentTextColor());
        tap(root, "starter-primary");
        assertEquals("1 action", label(root, "starter-count"));
        tap(root, "starter-secondary");
        assertEquals("2 actions", label(root, "starter-count"));
        tap(root, "starter-tertiary");
        assertEquals("3 actions", label(root, "starter-count"));
        tap(root, "starter-icon");
        assertEquals("4 actions", label(root, "starter-count"));
    }

    static void text(View root) {
        layout(root);
        TextView heading = (TextView)get(root, "heading");
        assertTrue(heading.isAccessibilityHeading());
        float density = heading.getResources().getDisplayMetrics().density;
        int heightDp = (int)Math.ceil(1.3f * heading.getTextSize() / density);
        assertEquals(dp(root, heightDp), heading.getHeight());
        TextView paragraph = (TextView)get(root, "paragraph");
        assertEquals(3, paragraph.getLineCount());
        assertEquals(dp(root, 72), paragraph.getHeight());
        TextView title = (TextView)get(root, "title");
        assertEquals(2, title.getLineCount());
        assertTrue(title.getLayout().getEllipsisCount(1) > 0);
        int height = get(root, "no-definition").getHeight();
        assertEquals(dp(root, 48), height);
        assertEquals(height, get(root, "definition").getHeight());
        assertEquals(height, get(root, "long-definition").getHeight());
        assertTrue((((TextView)get(root, "old-price")).getPaintFlags() & Paint.STRIKE_THRU_TEXT_FLAG) != 0);
        assertTrue((((TextView)get(root, "underline")).getPaintFlags() & Paint.UNDERLINE_TEXT_FLAG) != 0);
        assertTrue(((TextView)get(root, "price")).getFontFeatureSettings().contains("tnum"));
        assertTrue(((TextView)get(root, "note")).getTypeface().isItalic());
        TextView caption = (TextView)get(root, "caption");
        assertTrue(caption.getLetterSpacing() > 0);
        int n = caption.length();
        float advance = caption.getPaint().getRunAdvance(caption.getText(), 0, n, 0, n, false, n);
        assertEquals(dp(root, (int)Math.ceil(Math.ceil(advance) / density)), caption.getWidth());
        assertEquals("  Natural   spacing  ", label(root, "normal"));
        assertEquals("  Preserved   spacing  ", label(root, "pre-wrap"));
        assertEquals(.5f, get(root, "opacity").getAlpha(), .001f);
        assertFalse(get(root, "pointer").isClickable());
        TextView disabled = (TextView)get(root, "disabled");
        assertFalse(disabled.isEnabled());
        assertEquals(.6f, disabled.getAlpha(), .001f);
        assertEquals(Color.RED, disabled.getCurrentTextColor());
        Shared.Tray tray = (Shared.Tray)get(root, "strip");
        assertEquals(dp(root, 136), get(root, "first").getWidth());
        assertEquals(dp(root, 144), get(root, "second").getLeft());
        assertEquals(dp(root, 136), get(root, "second").getWidth());
        assertFalse(tray.canScrollHorizontally(1));
        render(root);
        scrollReducedViewport(tray);
    }

    private static void scrollReducedViewport(Shared.Tray tray) {
        // Keep the authored 280 dp row and offer a smaller viewport.
        resize(tray, 128, 80);
        assertTrue(tray.canScrollHorizontally(1));
        tray.scrollTo(dp(tray, 128), 0);
        assertEquals(dp(tray, 128), tray.getScrollX());
    }

    private static void ink(View root, String id, int expected) {
        Bitmap b = render(get(root, id));
        int count = 0;
        for (int y = 0; y < b.getHeight(); y++)
            for (int x = 0; x < b.getWidth(); x++)
                if (b.getPixel(x, y) == expected) count++;
        assertTrue(id + " missing " + Integer.toHexString(expected), count > 2);
    }

    static void vectors(View root, boolean night) {
        layout(root);
        assertEquals("Change icon", get(root, "icon-button").getContentDescription());
        ink(root, "plus", night ? 0xffabcdef : 0xff123456);
        ink(root, "filled", night ? 0xfffedcba : 0xff346789);
        ink(root, "row-icon-0", night ? 0xfff8fafc : 0xff0f172a);
        ink(root, "disabled-icon", 0xff008000);
        assertEquals(dp(root, 24), get(root, "disabled-button").getHeight());
        for (int n = 0; n < 8; n++) {
            View rowIcon = get(root, "row-icon-" + n);
            assertEquals("Row icon", rowIcon.getContentDescription());
            assertTrue(rowIcon.getLeft() > displayed(root, "Row " + n).getLeft());
        }
        assertEquals("Ready", label(root, "status"));
        ink(root, "search", Color.BLUE);
        tap(root, "icon-button");
        assertEquals("Pressed", label(root, "status"));
        ink(root, "search", Color.RED);
        tap(root, "disable");
        assertFalse(get(root, "disabled-button").isEnabled());
        assertEquals(115, Math.round(get(root, "disabled-button").getAlpha() * 255));
        ink(root, "disabled-icon", 0xff808080);
        tap(root, "disabled-button");
        assertEquals("Pressed", label(root, "status"));
        tap(root, "disable");
        assertTrue(get(root, "disabled-button").isEnabled());
        assertEquals(1f, get(root, "disabled-button").getAlpha(), 0f);
        tap(root, "disabled-button");
        assertEquals("Ready", label(root, "status"));
        int ticks = Integer.parseInt(label(root, "ticks"));
        tap(root, "unrelated");
        assertEquals(Integer.toString(ticks + 1), label(root, "ticks"));
        ink(root, "search", Color.BLUE);
    }

    static void tabs(Main main, View root, BlockingQueue<Reply> requests) throws Exception {
        layout(root);
        Reply request = next(requests, "products.example");
        assertEquals("/items", request.getURL().getPath());
        get(root, "pending");
        assertNull(root.findViewWithTag("row-31"));
        request.reply(200, "[{\"id\":31,\"title\":\"Canvas bag\"},{\"id\":45,\"title\":\"Flask\"}]");
        View bag = awaitTag(root, "row-31");
        layout(root);
        displayed(bag, "Canvas bag");
        displayed(get(root, "row-45"), "Flask");
        assertEquals(dp(root, 60), bag.getHeight());
        // Each tab requests 33%, leaving 1% of the row unallocated. At mdpi
        // the Rust scene gives each tab 132.65625 px of the 402 px row.
        String[] tabs = {"tab-home", "tab-search", "tab-saved"};
        float share = dp(root, 402) * .33f;
        for (int i = 0; i < tabs.length; i++) {
            View tab = get(root, tabs[i]);
            assertTrue(tab.getWidth() == (int)share || tab.getWidth() == Math.ceil(share));
            assertEquals((i + .5f) * share, tab.getX() + tab.getWidth() / 2f, .02f);
        }
        tap(root, "row-31");
        assertEquals("Product detail", label(root, "detail-title"));
        tap(root, "tab-search");
        assertEquals("Search products", label(root, "search-title"));
        tap(root, "tab-saved");
        assertEquals("Saved products", label(root, "saved-title"));
        tap(root, "tab-home");
        assertEquals("Product detail", label(root, "detail-title"));
        assertEquals(1, Native.canBack());
        main.onBackPressed();
        get(root, "screen-home");
        get(root, "row-31");
        tap(root, "cover");
        get(root, "cover-panel");
        tap(root, "uncover");
        assertNull(root.findViewWithTag("cover-panel"));
        assertTrue(requests.isEmpty());
    }

    static void product(View root) {
        layout(root);
        ViewGroup panel = (ViewGroup)get(root, "panel");
        assertEquals("", Main.testId(panel));
        assertEquals("Busy", panel.getStateDescription());
        assertTrue(displayed(root, "Details").isSelected());
        displayed(panel, "A waxed canvas tote.");
        click(root, "Reviews");
        displayed(panel, "4.8 from 210 reviews.");
        click(root, "Stock");
        displayed(panel, "12 in stock.");
        assertTrue(displayed(root, "Stock").isSelected());
        assertFalse(displayed(root, "Reviews").isSelected());
        assertTrue(((CompoundButton)displayed(panel, "All")).isChecked());
        click(root, "Open");
        assertTrue(((CompoundButton)displayed(panel, "Open")).isChecked());
        assertFalse(((CompoundButton)displayed(panel, "All")).isChecked());
        click(root, "Sort by price");
        TextView sort = displayed(panel, "Sort by price");
        assertTrue(sort.isSelected());
        assertTrue(sort.createAccessibilityNodeInfo().isChecked());
        click(root, "Reload");
        assertNull(panel.getStateDescription());
        ViewGroup row = (ViewGroup)((ViewGroup)root).getChildAt(2);
        ProgressBar reviews = (ProgressBar)row.getChildAt(0);
        ProgressBar upload = (ProgressBar)row.getChildAt(1);
        assertTrue(reviews.isIndeterminate());
        assertFalse(upload.isIndeterminate());
        assertEquals("Loading reviews", reviews.getContentDescription());
        assertEquals("Upload", upload.getContentDescription());
        assertEquals(ProgressBar.class.getName(), reviews.createAccessibilityNodeInfo().getClassName());
        assertEquals(ProgressBar.class.getName(), upload.createAccessibilityNodeInfo().getClassName());
        assertNull(reviews.createAccessibilityNodeInfo().getRangeInfo());
        assertEquals(reviews.getIndeterminateTintList().getDefaultColor(), upload.getProgressTintList().getDefaultColor());
        var initial = upload.createAccessibilityNodeInfo().getRangeInfo();
        assertNotNull(initial);
        assertEquals(android.view.accessibility.AccessibilityNodeInfo.RangeInfo.RANGE_TYPE_PERCENT, initial.getType());
        assertEquals(0f, initial.getMin(), 0f);
        assertEquals(100f, initial.getMax(), 0f);
        assertEquals(40f, initial.getCurrent(), .001f);
        assertEquals(.4f, (float)upload.getProgress() / upload.getMax(), .001f);
        click(root, "Upload more");
        assertEquals(.8f, (float)upload.getProgress() / upload.getMax(), .001f);
        assertEquals(80f, upload.createAccessibilityNodeInfo().getRangeInfo().getCurrent(), .001f);
        displayed(root, "Return policy");
        click(root, "Hide promo");
        assertEquals(View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS,
                ((View)displayed(root, "Free shipping this week").getParent()).getImportantForAccessibility());
        assertNull(find(root, "Cancel"));
        click(root, "Delete item");
        View alert = (View)displayed(root, "Cancel").getParent();
        assertEquals("Delete item?", alert.getAccessibilityPaneTitle());
        click(root, "Cancel");
        assertNull(find(root, "Cancel"));
        click(root, "Delete item");
        click(root, "Delete");
        assertNull(find(root, "Delete"));
    }
}
