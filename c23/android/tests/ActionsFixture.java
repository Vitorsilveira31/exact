package dev.exact.c23;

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

    @Test public void actions() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            ViewGroup page = (ViewGroup)content.getChildAt(0);
            resize(page, 390, 800);
            switch (System.getProperty("contract")) {
                case "corpus-let": readFrame(page); break;
                case "corpus-insets": focus(page); break;
                default: fail(System.getProperty("contract"));
            }
        } finally {
            activity.pause().stop().destroy();
        }
    }
}
