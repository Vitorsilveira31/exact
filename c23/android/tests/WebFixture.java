package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Typeface;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.TextView;
import java.nio.charset.StandardCharsets;
import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.ModernFixture.displayed;
import static org.junit.Assert.*;

final class WebFixture {
    private static void location(String path) {
        assertEquals(path, Native.decode(Native.location()));
    }

    private static void go(Main main, String path) {
        assertEquals(1, Native.go(path.getBytes(StandardCharsets.UTF_8)));
        main.refreshRows();
    }

    static void exercise(Main main, View root) {
        View page = (View)root.getParent();
        resize(page, 392, 844);
        Fixture.Picture hero = root.findViewWithTag("hero-image");
        assertEquals("Foldroom: a fixture shop", main.getTitle());
        assertEquals("Three folded objects on a shelf", hero.getContentDescription());
        Bitmap b = render(hero);
        assertTrue(b.getWidth() <= page.getWidth());
        assertEquals(b.getWidth(), b.getHeight()*2, 1);
        assertEquals(0xffefe9da, b.getPixel(0,0));
        assertEquals(0xffb67b47, b.getPixel(b.getWidth()/4, 3*b.getHeight()/5));
        tap(root, "nav-counter");
        tap(root, "counter-increment");
        assertEquals("1", label(root, "counter-value"));

        tap(root, "nav-products");
        tap(root, "filter-storage");
        location("/products?category=storage");
        assertNull(root.findViewWithTag("product-paper-lamp"));
        tap(root, "product-fold-box");
        location("/products/fold-box?category=storage");
        assertNotNull(root.findViewWithTag("product-detail"));
        tap(root, "cart-add");
        assertEquals("Cart: 1", label(root, "cart-badge"));
        tap(root, "product-return");
        location("/products?category=storage");
        tap(root, "filter-light");
        assertNull(root.findViewWithTag("product-fold-box"));
        assertNotNull(root.findViewWithTag("product-paper-lamp"));
        go(main, "/products/unknown");
        assertEquals("Object not found", main.getTitle());
        assertNotNull(root.findViewWithTag("product-missing"));

        tap(root, "nav-docs");
        resize(page, 392, 844);
        frames(3);
        tap(root, "article-images-link");
        location("/docs#images");
        frames(3);
        assertTrue("fragment scroll", page.getScrollY() > 0);
        Fixture.Picture object = root.findViewWithTag("article-image");
        assertEquals("The fixture object drawn with a fixed outline", object.getContentDescription());
        Bitmap image = render(object);
        assertEquals(0xffd5aa74, image.getPixel(image.getWidth()/3, image.getHeight()/2));
        TextView code = displayed(root, "/products?category=storage\n/products/fold-box?category=storage\n/docs#repeat");
        assertEquals(Typeface.MONOSPACE, code.getTypeface());
        assertTrue(code.isTextSelectable());
        View table = root.findViewWithTag("article-table");
        int[] left = new int[2], right = new int[2];
        displayed(table, "Object").getLocationOnScreen(left);
        displayed(table, "Shared cart").getLocationOnScreen(right);
        assertTrue(left[0] < right[0]);
        assertEquals(left[1], right[1]);

        tap(root, "nav-form");
        frames(3);
        assertEquals(0, page.getScrollY());
        EditText input = root.findViewWithTag("reply-address");
        input.setText("example");
        tap(root, "form-submit");
        assertNotNull(root.findViewWithTag("form-error"));
        input.setText("a@example.net");
        input.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertNotNull(root.findViewWithTag("form-success"));

        tap(root, "nav-live");
        assertEquals("0 updates", label(root, "live-count"));
        tap(root, "live-mark");
        frames(65);
        assertEquals("1 update", label(root, "live-count"));
        assertEquals("Box folded", label(root, "live-item-0"));
        frames(266);
        assertEquals("5 updates", label(root, "live-count"));
        assertEquals("Shelf cleared", label(root, "live-item-4"));
        assertEquals("Marked", label(root, "live-mark-state"));
        assertTrue(Native.timerDelay(0) < 0);
        tap(root, "nav-home");
        tap(root, "nav-live");
        assertEquals("0 updates", label(root, "live-count"));
        assertEquals("Unmarked", label(root, "live-mark-state"));
        go(main, "/missing-page");
        assertEquals("Page not found", main.getTitle());
        assertNotNull(root.findViewWithTag("notfound-page"));
        tap(root, "missing-home");
        location("/");
    }
}
