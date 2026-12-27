package dev.exact.c23;

import android.app.DatePickerDialog;
import android.app.TimePickerDialog;
import android.content.DialogInterface;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.SeekBar;
import android.widget.Spinner;
import android.widget.TextView;
import org.robolectric.shadows.ShadowDialog;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class TourFixture {
    private static void layout(View root) { resize((View)root.getParent(), 428, 926); }

    private static TextView find(View v, String prefix) {
        if (v instanceof TextView && ((TextView)v).getText().toString().startsWith(prefix)) return (TextView)v;
        if (v instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)v;
            for (int i = 0; i < group.getChildCount(); i++) {
                TextView child = find(group.getChildAt(i), prefix);
                if (child != null) return child;
            }
        }
        return null;
    }

    private static void date(int day) {
        DatePickerDialog picker = (DatePickerDialog)ShadowDialog.getLatestDialog();
        assertTrue(picker.isShowing());
        picker.updateDate(2026, 7, day);
        picker.getButton(DialogInterface.BUTTON_POSITIVE).performClick();
        frames(2);
    }

    private static void time(int h, int m) {
        TimePickerDialog picker = (TimePickerDialog)ShadowDialog.getLatestDialog();
        assertTrue(picker.isShowing());
        picker.updateTime(h, m);
        picker.getButton(DialogInterface.BUTTON_POSITIVE).performClick();
        frames(2);
    }

    private static String read(View root, String tag) {
        Tour.DateField field = root.findViewWithTag(tag);
        return Native.decode(Native.text(field.node));
    }

    static void exercise(View root) {
        layout(root);
        int[] weights = {400, 400, 500, 600, 700, 600, 700};
        assertEquals(7, Native.faceCount());
        for (int i = 0; i < weights.length; i++) {
            assertEquals(weights[i], Native.faceWeight(i));
            assertEquals(i == 1 ? 1 : 0, Native.faceItalic(i));
            assertEquals(i < 5 ? "Exposure Sans" : "Exciting Lilt", Native.decode(Native.faceName(i)));
        }
        TextView clock = find(root.findViewWithTag("lock-clock"), "9:41");
        assertNotNull(clock);
        assertEquals(600, clock.getTypeface().getWeight());
        assertEquals(dp(root, 112), clock.getTextSize(), 1);
        assertTrue(clock.getHeight() < dp(root, 160));
        assertTrue(root.findViewWithTag("notification-nico").getHeight() > 0);
        render(root);
        tap(root, "notification-nico");
        assertNotNull(root.findViewWithTag("thread-screen"));
        tap(root, "thread-back");
        assertNotNull(root.findViewWithTag("lock-screen"));
        tap(root, "lock-clock");
        layout(root);
        assertNotNull(root.findViewWithTag("home-screen"));
        assertTrue(root.findViewWithTag("dock-settings").getLeft() > root.findViewWithTag("dock-messages").getLeft());
        tap(root, "dock-settings");
        layout(root);
        CompoundButton air = root.findViewWithTag("toggle-airplane");
        CompoundButton bluetooth = root.findViewWithTag("toggle-bluetooth");
        assertFalse(air.isChecked());
        assertTrue(bluetooth.isChecked());
        air.performClick();
        bluetooth.performClick();
        assertTrue(air.isChecked());
        assertFalse(bluetooth.isChecked());
        tap(root, "date");
        date(18);
        tap(root, "time");
        time(16, 0);
        tap(root, "alarm");
        date(19);
        time(6, 20);
        assertEquals("2026-08-18", read(root, "date"));
        assertEquals("16:00", read(root, "time"));
        assertEquals("2026-08-19T06:20", read(root, "alarm"));
        tap(root, "row-display");
        layout(root);
        View display = root.findViewWithTag("display-screen");
        assertTrue(find(display, "An italic").getTypeface().isItalic());
        TextView title = find(display, "Display & Text Size");
        TextView body = find(display, "The quick brown");
        assertEquals(700, title.getTypeface().getWeight());
        Spinner appearance = root.findViewWithTag("appearance");
        appearance.setSelection(2);
        frames(3);
        assertEquals(2, appearance.getSelectedItemPosition());
        SeekBar scale = root.findViewWithTag("text-size");
        assertEquals(15, scale.getProgress());
        assertEquals(40, scale.getMax());
        int code = KeyEvent.KEYCODE_DPAD_RIGHT;
        for (int j = 0; j < 25; j++) scale.onKeyDown(code, new KeyEvent(KeyEvent.ACTION_DOWN, code));
        assertEquals(40, scale.getProgress());
        assertEquals(dp(root, 17), title.getTextSize(), 1);
        assertEquals(dp(root, 17) * 1.25, body.getTextSize(), 1);
        tap(root, "specimen-later");
        assertEquals("16:00", read(root, "time"));
        tap(root, "home-bar");
        tap(root, "dock-messages");
        for (String id : new String[]{"nico", "crew", "mom", "james", "builds", "ortega"}) {
            tap(root, "conversation-" + id);
            layout(root);
            assertNotNull(root.findViewWithTag("thread-screen"));
            EditText field = root.findViewWithTag("composer");
            field.setText("Olá " + id);
            assertNotNull(root.findViewWithTag("send"));
            if (id.equals("nico")) field.onEditorAction(EditorInfo.IME_ACTION_DONE);
            else tap(root, "send");
            assertEquals("", field.getText().toString());
            tap(root, "thread-back");
            assertNotNull(root.findViewWithTag("messages-list"));
        }
    }
}
