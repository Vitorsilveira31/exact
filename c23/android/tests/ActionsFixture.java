package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.Color;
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
public final class ActionsFixture {
    private static void readFrame(ViewGroup page) {
        View bay = page.getChildAt(0);
        displayed(page, "0 0");
        assertTrue(bay.getHeight() > 0);
        tap(page, "read");
        int height = Math.round(bay.getHeight() / bay.getResources().getDisplayMetrics().density);
        displayed(page, height + " " + (2 * height));
        tap(page, "step");
        displayed(page, "6 5 5");
        tap(page, "double");
        displayed(page, "12");
    }

    private static void focus(ViewGroup page) {
        View field = page.findViewWithTag("note");
        View dismiss = page.findViewWithTag("dismiss");
        assertTrue(field.requestFocus());
        displayed(page, "editing");
        assertTrue(dismiss.requestFocusFromTouch());
        displayed(page, "idle");
    }

    // Coordinates are in the schema's 24-unit symbol box. Each of the
    // three outlines has a different stroke and an unpainted interior.
    private static void symbol(ViewGroup page, String id, String name, int side, int x, int y) {
        ViewGroup button = page.findViewWithTag(id);
        assertNotNull(id, button);
        Images.Photo icon = (Images.Photo)button.getChildAt(0);
        assertEquals("symbol:" + name, Native.decode(Native.icon(icon.node)));
        assertEquals(dp(page, side), icon.getWidth());
        assertEquals(dp(page, side), icon.getHeight());
        assertNotNull(name, icon.getDrawable());
        if (id.startsWith("tab-")) {
            // The foreground on the original main element reaches both tab images.
            assertNotNull(name, icon.getImageTintList());
            assertEquals(name, 0xff111111, icon.getImageTintList().getDefaultColor());
        }
        Bitmap pixels = render(icon);
        int width = pixels.getWidth();
        assertTrue(name, Color.alpha(pixels.getPixel(width * x / 24, width * y / 24)) > 192);
        int interior = name.equals("compose") ? 16 : 11;
        assertEquals(name, 0, Color.alpha(pixels.getPixel(width / 2, width * interior / 24)));
    }

    private static void accessibility(ViewGroup page) {
        symbol(page, "unnamed", "compose", 20, 5, 12);
        tap(page, "name-it");
        tap(page, "unnamed");
        displayed(page, "Count 1");
        symbol(page, "unnamed", "compose", 20, 5, 12);
    }

    private static Bitmap curve(String data) {
        Bitmap pixels = Bitmap.createBitmap(96, 48, Bitmap.Config.ARGB_8888);
        android.graphics.Path path = new android.graphics.Path();
        Svg.pathData(path, data);
        android.graphics.Paint paint = new android.graphics.Paint(android.graphics.Paint.ANTI_ALIAS_FLAG);
        paint.setStyle(android.graphics.Paint.Style.STROKE);
        paint.setStrokeWidth(2);
        new android.graphics.Canvas(pixels).drawPath(path, paint);
        return pixels;
    }

    private static void smoothCurves() {
        assertTrue(curve("M4 24 C4 8 14 8 18 24 s10 16 14 0 10 -16 14 0 S56 40 60 24 L64 24 s10 -16 14 0")
                .sameAs(curve("M4 24 C4 8 14 8 18 24 22 40 28 40 32 24 36 8 42 8 46 24 50 40 56 40 60 24 "
                        + "L64 24 C64 24 74 8 78 24")));
        assertTrue(curve("M4 24 Q12 8 20 24 t16 0 16 0 T68 24 H74 t16 0")
                .sameAs(curve("M4 24 Q12 8 20 24 28 40 36 24 44 8 52 24 60 40 68 24 H74 Q74 24 90 24")));
        assertTrue(curve("M4 24 Q12 8 20 24 S32 40 44 24 T64 24")
                .sameAs(curve("M4 24 Q12 8 20 24 C20 24 32 40 44 24 Q44 24 64 24")));
    }

    private static void tabs(ViewGroup page) {
        smoothCurves();
        symbol(page, "tab-home", "home", 22, 12, 3);
        symbol(page, "tab-saved", "heart", 22, 12, 20);
        tap(page, "tab-saved");
        assertTrue(page.findViewWithTag("tab-saved").isSelected());
        assertFalse(page.findViewWithTag("tab-home").isSelected());
        tap(page, "tab-home");
        assertTrue(page.findViewWithTag("tab-home").isSelected());
        assertFalse(page.findViewWithTag("tab-saved").isSelected());
    }

    @Test public void actions() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            ViewGroup page = (ViewGroup)content.getChildAt(0);
            resize(page, 390, 800);
            switch (System.getProperty("contract")) {
                case "corpus-let": readFrame(page); break;
                case "corpus-insets": focus(page); break;
                case "corpus-accessibility": accessibility(page); break;
                case "corpus-tabs": tabs(page); break;
                default: fail(System.getProperty("contract"));
            }
        } finally {
            activity.pause().stop().destroy();
        }
    }
}
