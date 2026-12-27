package dev.exact.c23;

import android.app.Dialog;
import android.graphics.Color;
import android.graphics.Insets;
import android.graphics.drawable.ColorDrawable;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.widget.ImageView;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class NavigationFixture {
    private static Material.TopBar bar(View root, String title) {
        return (Material.TopBar)displayed(root, title).getParent();
    }

    private static void back(View root, String title) {
        View back = bar(root, title).getChildAt(0);
        assertEquals("Back", back.getContentDescription());
        assertEquals(View.VISIBLE, back.getVisibility());
        assertTrue(back.performClick());
    }

    static void exercise(Main main, View root) {
        View page = (View)root.getParent();
        resize(page, 402, 680);
        page.dispatchApplyWindowInsets(new WindowInsets.Builder().setInsets(
                WindowInsets.Type.systemBars(), Insets.of(0, 16, 0, 8)).build());
        displayed(root, "0");
        Material.TopBar home = bar(root, "Home");
        assertEquals(View.GONE, home.getChildAt(0).getVisibility());
        assertTrue(root.findViewWithTag("external").isClickable());
        Orientation.Scroller body = root.findViewWithTag("home-body");
        resize(page, 402, 680);
        assertTrue(body.getTop() >= home.getBottom());
        assertTrue(body.getTop() > 0);
        tap(root, "detail");
        displayed(root, "Detail screen");
        assertEquals("1 move", label(root, "detail-moves"));
        ImageView ready = root.findViewWithTag("detail-ready");
        assertEquals("Ready", ready.getContentDescription());
        assertNotNull(ready.getDrawable());
        back(root, "Detail");
        displayed(root, "1");
        assertFalse(ready.isShown());
        tap(root, "chrome");
        assertEquals(Color.TRANSPARENT, ((ColorDrawable)home.getBackground()).getColor());
        tap(root, "cover");
        assertEquals(0, page.getPaddingTop());
        tap(root, "pad");
        assertFalse(body.isVerticalScrollBarEnabled());
        tap(root, "chrome");
        resize(page, 402, 680);
        assertEquals(View.GONE, home.getVisibility());
        assertEquals(16, ((View)body.getParent()).getPaddingTop());
        assertTrue(body.getTop() < home.getMinimumHeight());
        tap(root, "reset");
        assertEquals(16, page.getPaddingTop());
        assertEquals(View.VISIBLE, home.getVisibility());
        assertTrue(body.isVerticalScrollBarEnabled());
        tap(root, "detail");
        assertEquals("2 moves", label(root, "detail-moves"));
        main.onBackPressed();
        displayed(root, "2");
        resize(page, 402, 680);
        int top = home.getTop();
        body.scrollTo(0, dp(root, 350));
        assertEquals(dp(root, 350), body.getScrollY());
        assertEquals(top, home.getTop());
        body.scrollTo(0, 0);

        tap(root, "pad");
        Dialog sheet = open(root, "sheet");
        assertEquals("medium large", Native.decode(Native.detents()));
        View modal = sheet.getWindow().getDecorView();
        Material.TopBar sheetBar = bar(modal, "Sheet");
        int medium = sheet.getWindow().getAttributes().height;
        assertTrue(medium > 0);
        assertTrue(sheetBar.performClick());
        assertTrue(sheet.getWindow().getAttributes().height > medium);
        assertTrue(sheetBar.performClick());
        assertEquals(medium, sheet.getWindow().getAttributes().height);
        tap(modal, "sheet-bar");
        assertEquals(Color.TRANSPARENT, ((ColorDrawable)sheetBar.getBackground()).getColor());
        tap(modal, "sheet-reload");
        assertNull(modal.findViewWithTag("sheet-body"));
        tap(modal, "sheet-load");
        assertTrue(modal.findViewWithTag("sheet-body").getPaddingTop() >= dp(root, 96));
        tap(modal, "sheet-bar");
        sheet.cancel();
        assertFalse(sheet.isShowing());
        assertEquals("", Native.decode(Native.detents()));

        tap(root, "reset");
        Dialog fit = open(root, "fit");
        View fitted = fit.getWindow().getDecorView();
        assertEquals("fit-content large", Native.decode(Native.detents()));
        assertEquals(ViewGroup.LayoutParams.WRAP_CONTENT, fit.getWindow().getAttributes().height);
        Material.TopBar fitBar = bar(fitted, "Fitted sheet");
        View resize = displayed(fitted, "Resize sheet");
        View pane = (View)resize.getParent().getParent();
        assertEquals(dp(root, 240), pane.getLayoutParams().height);
        assertTrue(resize.performClick());
        assertEquals(dp(root, 288), pane.getLayoutParams().height);
        assertTrue(displayed(fitted, "Toggle sheet bar").performClick());
        assertEquals(View.GONE, fitBar.getVisibility());
        assertTrue(displayed(fitted, "Toggle bottom edge").performClick());
        assertEquals(0, ((View)fitBar.getParent()).getPaddingBottom());
        assertTrue(displayed(fitted, "Close sheet").performClick());
        assertFalse(fit.isShowing());
        assertEquals(0, Native.canBack());
        displayed(root, "4");
    }
}
