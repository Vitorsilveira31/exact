package dev.exact.c23;

import android.app.Dialog;
import android.graphics.Color;
import android.text.InputType;
import android.text.Layout;
import android.text.Spanned;
import android.text.style.StrikethroughSpan;
import android.text.style.StyleSpan;
import android.text.style.TypefaceSpan;
import android.text.style.UnderlineSpan;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.EditText;
import android.widget.TextView;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class AdditionsFixture {
    private static void layout(View root) {
        resize((View)root.getParent(), 402, 920);
    }

    private static View content(Dialog dialog) {
        return dialog.getWindow().getDecorView();
    }

    static void alerts(View root) {
        layout(root);
        Dialog alert = open(root, "open");
        displayed(content(alert), "This cannot be undone.");
        tap(content(alert), "keep");
        assertFalse(alert.isShowing());
        assertEquals("keep|1", label(root, "state"));
        alert = open(root, "open");
        tap(content(alert), "remove");
        assertFalse(alert.isShowing());
        assertEquals("remove|2", label(root, "state"));
        tap(root, "widen");
        assertTrue(displayed(root, "Disable action").performClick());
        alert = open(root, "open");
        assertEquals("Another action", label(content(alert), "keep"));
        assertFalse(content(alert).findViewWithTag("remove").isEnabled());
        tap(content(alert), "cancel");
        assertEquals("remove|3", label(root, "state"));
        Dialog guarded = open(root, "open-guarded");
        guarded.cancel();
        assertTrue(guarded.isShowing());
        assertEquals("cancels:1", label(root, "cancels"));
        assertEquals("remove|3", label(root, "state"));
        assertTrue(displayed(content(guarded), "Done guarded").performClick());
        assertFalse(guarded.isShowing());
        assertEquals("remove|4", label(root, "state"));
        Dialog sheet = open(root, "open-sheet");
        Orientation.Panel panel = content(sheet).findViewWithTag("sheet");
        assertEquals(dp(root, 240), panel.overlay.getLayoutParams().height);
        assertTrue(displayed(content(sheet), "Resize").performClick());
        assertEquals(dp(root, 288), panel.overlay.getLayoutParams().height);
        tap(content(sheet), "close-sheet");
        assertFalse(sheet.isShowing());
        assertEquals("remove|5", label(root, "state"));
    }

    private static void hover(View view, int action) {
        long time = android.os.SystemClock.uptimeMillis();
        MotionEvent e = MotionEvent.obtain(time, time, action, 3, 3, 0);
        e.setSource(InputDevice.SOURCE_MOUSE);
        try {
            assertTrue(view.dispatchGenericMotionEvent(e));
        } finally {
            e.recycle();
        }
    }

    static void appearance(View root) {
        layout(root);
        View faded = root.findViewWithTag("faded");
        assertEquals(0f, faded.getAlpha(), 0f);
        tap(root, "transparent-hit");
        assertEquals("1", label(root, "count"));
        assertFalse(root.findViewWithTag("inherited-none").isClickable());
        tap(root, "restored");
        assertEquals("2", label(root, "count"));
        TextView styled = root.findViewWithTag("styled-disabled");
        assertFalse(styled.isEnabled());
        assertEquals(Color.RED, styled.getCurrentTextColor());
        assertEquals(.4f, styled.getAlpha(), .001f);
        tap(root, "toggle-disabled");
        assertTrue(styled.isEnabled());
        assertEquals(Color.BLUE, styled.getCurrentTextColor());
        assertEquals(1f, styled.getAlpha(), 0f);
        tap(root, "styled-disabled");
        assertEquals("3", label(root, "count"));
        Shared.Tray snap = root.findViewWithTag("snap");
        assertEquals(dp(root, 300), snap.getWidth());
        assertEquals(dp(root, 900), snap.content.getWidth());
        snap.scrollTo(dp(root, 250), 0);
        assertEquals(dp(root, 250), snap.getScrollX());
        View offset = (View)displayed(root, "Offset").getParent();
        assertEquals(dp(root, 24), offset.getPaddingLeft());
        assertTrue(offset.getHeight() >= dp(root, 52));
        View title = (View)displayed(root, "Peaks").getParent();
        View group = (View)title.getParent();
        View next = (View)displayed(root, "Valleys").getParent().getParent();
        assertTrue(next.getTop() - group.getTop() >= dp(root, 44 + 240 + 6 * 52 + 17));
        tap(root, "advance");
        assertEquals(.5f, faded.getAlpha(), 0f);
        assertEquals(dp(root, 31), offset.getPaddingLeft());
        View header = (View)displayed(root, "Valleys").getParent();
        displayed(root, "Water");
        hover(header, MotionEvent.ACTION_HOVER_ENTER);
        displayed(root, "Lake");
        hover(header, MotionEvent.ACTION_HOVER_EXIT);
        displayed(root, "Water");
        tap(root, "advance");
        assertEquals(1f, faded.getAlpha(), 0f);
    }

    private static void padding(EditText field, int l, int t, int r, int b) {
        assertEquals(dp(field, l), field.getPaddingLeft());
        assertEquals(dp(field, t), field.getPaddingTop());
        assertEquals(dp(field, r), field.getPaddingRight());
        assertEquals(dp(field, b), field.getPaddingBottom());
    }

    static void fields(View root) {
        layout(root);
        EditText name = root.findViewWithTag("name");
        Material.Field tinted = root.findViewWithTag("tinted");
        EditText draft = (EditText)((ViewGroup)root).getChildAt(3);
        assertFalse(name.hasFocus() || tinted.hasFocus() || draft.hasFocus());
        assertEquals("Draft", draft.getContentDescription());
        assertEquals(dp(root, 200), name.getWidth());
        assertEquals(dp(root, 64), name.getHeight());
        assertEquals(tinted.getLineHeight(), tinted.getHeight());
        padding(name, 14, 14, 14, 14);
        assertEquals("Your name", name.getHint().toString());
        assertTrue((name.getInputType() & InputType.TYPE_TEXT_FLAG_CAP_WORDS) != 0);
        assertEquals(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_NEXT, name.getImeOptions());
        assertEquals(View.AUTOFILL_HINT_NAME, name.getAutofillHints()[0]);
        assertEquals(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES, tinted.getInputType());
        assertEquals(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_DONE, tinted.getImeOptions());
        assertEquals(0x80ff0000, tinted.getCurrentHintTextColor());
        tap(root, "advance");
        padding(name, 19, 3, 7, 5);
        assertEquals("Full name", name.getHint().toString());
        assertEquals(0, name.getInputType() & InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS);
        assertEquals(InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS, name.getInputType() & InputType.TYPE_MASK_VARIATION);
        assertTrue((name.getInputType() & InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS) != 0);
        assertEquals(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_SEND, name.getImeOptions());
        assertEquals(View.IMPORTANT_FOR_AUTOFILL_NO, name.getImportantForAutofill());
        assertEquals(Color.BLUE, tinted.getCurrentHintTextColor());
        assertEquals(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_SEARCH, draft.getImeOptions());
        tap(root, "advance");
        padding(name, 0, 0, 0, 0);
        assertTrue(android.text.TextUtils.isEmpty(name.getHint()));
        assertEquals(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_DONE, name.getImeOptions());
        assertTrue((name.getInputType() & InputType.TYPE_TEXT_FLAG_CAP_SENTENCES) != 0);
        assertEquals(tinted.defaultHints, tinted.getHintTextColors());
        assertEquals(0xff64748b, tinted.getCurrentHintTextColor());
        assertEquals(EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_ACTION_DONE, draft.getImeOptions());
        assertEquals(0, name.getInputType() & InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        assertTrue(name.requestFocus());
        assertTrue(name.hasFocus());
    }

    static void tier2(View root) {
        layout(root);
        TextView inline = displayed(root,
                "Inline runs: bold, serif italic, monospace, underlined, and struck in one paragraph.");
        assertTrue(inline.isTextSelectable());
        Spanned text = (Spanned)inline.getText();
        assertEquals(2, text.getSpans(0, text.length(), StyleSpan.class).length);
        assertEquals(2, text.getSpans(0, text.length(), TypefaceSpan.class).length);
        assertEquals(1, text.getSpans(0, text.length(), UnderlineSpan.class).length);
        assertEquals(1, text.getSpans(0, text.length(), StrikethroughSpan.class).length);
        TextView headline = displayed(root, "Balanced headlines eliminate lonely orphan words across responsive widths.");
        assertEquals(Layout.BREAK_STRATEGY_BALANCED, headline.getBreakStrategy());
        View col = (View)inline.getParent();
        assertEquals(dp(root, 280), col.getWidth());
        int narrow = 0;
        for (int width : new int[]{190, 270, 330}) {
            View button = (View)displayed(root, width + " pt").getParent();
            assertTrue(button.performClick());
            layout(root);
            displayed(root, "Contract → CoreLayout → exact-text · " + width + " pt · Long-press text to select & copy");
            assertEquals(dp(root, width), col.getWidth());
            if (width == 190) narrow = headline.getLineCount();
            if (width == 330) assertTrue(headline.getLineCount() < narrow);
        }
        displayed(root, "Mixed BiDi: Hello مرحبا שלום 世界 — 12345 🚀🎨📱");
    }
}
