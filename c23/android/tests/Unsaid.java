package dev.exact.c23;

import android.app.Dialog;
import android.content.ClipboardManager;
import android.content.Intent;
import android.text.InputType;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.HorizontalScrollView;
import android.widget.PopupWindow;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.TextView;

import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowApplication;
import org.robolectric.shadows.ShadowDialog;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class Unsaid {
    private static View dialog() {
        Dialog alert = ShadowDialog.getLatestDialog();
        assertTrue(alert.isShowing());
        return alert.getWindow().getDecorView();
    }
    private static EditText input(View root, String id, String value) {
        EditText field = root.findViewWithTag(id);
        assertNotNull(id, field);
        field.setText(value);
        return field;
    }

    static void exercise(Main main, View root) {
        View page = (View)root.getParent();
        resize(page, 470, 965);
        ShadowApplication app = Shadow.extract(main.getApplication());
        ShadowActivity outgoing = Shadow.extract(main);
        assertEquals("Nothing written", label(root, "heading"));
        input(root, "field", "Olá");
        tap(root, "button");
        assertEquals("The next page", label(root, "next-heading"));
        main.onBackPressed();
        assertEquals("Olá", label(root, "field"));

        tap(root, "open-colours");
        resize(page, 470, 965);
        ViewGroup cards = root.findViewWithTag("cards");
        assertEquals(12, cards.getChildCount());
        assertEquals(cards.getChildAt(0).getTop(), cards.getChildAt(1).getTop());
        assertTrue(cards.getChildAt(2).getTop() > cards.getChildAt(0).getTop());
        ProgressBar progress = root.findViewWithTag("progress");
        SeekBar range = root.findViewWithTag("range");
        assertEquals(60, range.getProgress());
        assertEquals(60, progress.getProgress());
        TextView accent = root.findViewWithTag("accent-text");
        int original = accent.getCurrentTextColor();
        tap(root, "author");
        assertEquals("The platform's accent", label(root, "author"));
        assertNotEquals(original, accent.getCurrentTextColor());
        assertEquals(accent.getCurrentTextColor(), progress.getProgressTintList().getDefaultColor());
        tap(root, "haptic");
        assertEquals("Asked for a haptic: success", label(root, "said"));
        tap(root, "press-haptic");
        assertEquals("Pressed, with a press haptic", label(root, "said"));
        tap(root, "copy");
        assertEquals("Copied from Unsaid", main.getSystemService(ClipboardManager.class)
                .getPrimaryClip().getItemAt(0).getText().toString());
        tap(root, "share");
        Intent chooser = outgoing.getNextStartedActivity();
        assertEquals(Intent.ACTION_CHOOSER, chooser.getAction());
        Intent share = chooser.getParcelableExtra(Intent.EXTRA_INTENT);
        assertEquals(Intent.ACTION_SEND, share.getAction());
        assertEquals("Shared from Unsaid\nhttps://example.com/unsaid", share.getStringExtra(Intent.EXTRA_TEXT));
        tap(root, "open-url");
        assertEquals("https://example.com/", outgoing.getNextStartedActivity().getDataString());
        tap(root, "link-web");
        assertEquals(Intent.ACTION_VIEW, outgoing.getNextStartedActivity().getAction());
        tap(root, "link-mail");
        assertEquals(Intent.ACTION_SENDTO, outgoing.getNextStartedActivity().getAction());
        tap(root, "link-phone");
        assertEquals(Intent.ACTION_DIAL, outgoing.getNextStartedActivity().getAction());
        assertEquals("", Native.decode(Native.effectKind()));
        main.onBackPressed();

        tap(root, "open-form");
        resize(page, 470, 965);
        assertNotNull(root.findViewWithTag("f-extra-9"));
        assertNull(root.findViewWithTag("f-extra-10"));
        EditText email = input(root, "f-email", "a@example.com");
        assertEquals(InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS, email.getInputType() & InputType.TYPE_MASK_VARIATION);
        EditText secret = input(root, "f-password", "test");
        assertEquals(InputType.TYPE_TEXT_VARIATION_PASSWORD, secret.getInputType() & InputType.TYPE_MASK_VARIATION);
        assertEquals(InputType.TYPE_CLASS_NUMBER, input(root, "f-number", "42").getInputType() & InputType.TYPE_MASK_CLASS);
        input(root, "f-extra-9", "extra");
        input(root, "f-lower", "AÇÃO TESTE");
        assertEquals("ação teste", label(root, "f-lower"));
        input(root, "f-max", "123456789");
        assertEquals("12345", label(root, "f-max"));
        assertEquals(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_NEXT, input(root, "f-first", "A").getImeOptions());
        input(root, "f-second", "B");
        input(root, "f-last", "C").onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("Submitted: A / B / C", label(root, "sent"));
        assertEquals("extra", label(root, "f-extra-9"));
        main.onBackPressed();

        tap(root, "open-surfaces");
        resize(page, 470, 965);
        assertNull(root.findViewWithTag("about"));
        tap(root, "about-open");
        PopupWindow about = app.getLatestPopupWindow();
        assertTrue(about.isShowing());
        tap(about.getContentView(), "about-done");
        assertFalse(about.isShowing());
        tap(root, "held");
        assertEquals("Chose: the row", label(root, "chose"));
        assertTrue(root.findViewWithTag("held").performLongClick());
        assertEquals("Held: the row", label(root, "chose"));
        tap(app.getLatestPopupWindow().getContentView(), "menu-rename");
        assertEquals("Chose: Rename", label(root, "chose"));
        for (String tag : new String[]{"more", "more-bottom", "more-corner"}) {
            tap(root, tag);
            assertTrue(app.getLatestPopupWindow().isShowing());
            tap(app.getLatestPopupWindow().getContentView(), "menu-delete");
            assertFalse(app.getLatestPopupWindow().isShowing());
            tap(dialog(), "confirm-cancel");
            assertEquals(-1, Native.dialog());
        }
        tap(root, "ask");
        tap(dialog(), "confirm-delete");
        assertEquals("Chose: Delete", label(root, "chose"));
        tap(root, "ask-three");
        tap(dialog(), "three-discard");
        assertEquals("Chose: Discard", label(root, "chose"));
        input(root, "ask-field", "ask");
        assertNotNull(dialog().findViewWithTag("confirm-delete"));
        main.onBackPressed();
        assertEquals(-1, Native.dialog());
        main.onBackPressed();

        tap(root, "open-rows");
        resize(page, 470, 965);
        Lists rows = root.findViewWithTag("rows");
        assertTrue(rows.rows.getChildCount() < 40);
        HorizontalScrollView strip = rows.findViewWithTag("strip");
        ScrollView nested = rows.findViewWithTag("nested");
        assertTrue(strip.canScrollHorizontally(1));
        assertTrue(nested.canScrollVertically(1));
        assertFalse(rows.findViewWithTag("row-1").performClick());
        tap(rows, "row-3");
        assertEquals("Pressed row 3", label(root, "picked"));
        tap(root, "jump");
        resize(page, 470, 965);
        assertEquals(dp(root, 8608), rows.port.getScrollY());
        tap(rows, "row-150");
        assertEquals("Pressed row 150", label(root, "picked"));
        tap(root, "jump");
        resize(page, 470, 965);
        tap(rows, "row-60");
        assertEquals("Pressed row 60", label(root, "picked"));
        rows.port.scrollTo(0, rows.rows.getHeight());
        tap(rows, "row-239");
        assertEquals("Pressed row 239", label(root, "picked"));
        main.onBackPressed();
        assertEquals("Olá", label(root, "field"));
    }
}
