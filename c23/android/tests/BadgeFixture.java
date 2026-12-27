package dev.exact.c23;

import android.app.AlertDialog;
import android.graphics.Bitmap;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.SeekBar;

import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.ModernFixture.displayed;
import static org.junit.Assert.*;

final class BadgeFixture {
    private static int color(Bitmap image, int x, int y) {
        int side = Math.min(image.getWidth(), image.getHeight());
        return image.getPixel((image.getWidth() - side) / 2 + x * side / 480,
                (image.getHeight() - side) / 2 + y * side / 480);
    }

    static void exercise(Main main, View root) {
        resize((View)root.getParent(), 402, 920);
        Badge.Preview preview = main.badge.preview;
        assertEquals(dp(root, 354), preview.getWidth());
        assertTrue(preview.getHeight() >= preview.getWidth());
        displayed(root, "Original");
        displayed(root, "Crop badge");
        Bitmap original = render(preview);
        assertEquals(0xfffcd55a, color(original, 14, 14));
        assertEquals(0xff212137, color(original, 240, 180));
        assertEquals(0xffffbba6, color(original, 240, 280));
        assertEquals(0xff80e2c1, color(original, 240, 230));

        AlertDialog dialog = (AlertDialog)open(root, "edit");
        dialog.cancel();
        frames(3);
        displayed(root, "Cancelled. Your badge is unchanged.");
        assertNull(root.findViewWithTag("reset"));
        dialog = (AlertDialog)open(root, "edit");
        View controls = dialog.getWindow().getDecorView();
        SeekBar zoom = controls.findViewWithTag("zoom");
        Badge.Preview area = controls.findViewWithTag("crop");
        resize(area, 240, 240);
        zoom.setProgress(20);
        displayed(controls, "480 px");
        assertEquals(240, area.square.x);
        touch(area, MotionEvent.ACTION_DOWN, 20, 30);
        touch(area, MotionEvent.ACTION_MOVE, 52, 30);
        touch(area, MotionEvent.ACTION_UP, 52, 30);
        assertEquals(176, area.square.x, 1);
        assertTrue(area.onKeyDown(KeyEvent.KEYCODE_DPAD_LEFT, null));
        assertEquals(188, area.square.x, 1);
        tap(controls, "rotate");
        assertEquals(1, area.square.turns);
        assertEquals(188, area.square.y, 1);
        assertEquals(240, area.square.x);
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).performClick();
        frames(3);
        displayed(root, "Edit again");
        displayed(root, "480 × 480 px");
        displayed(root, "Badge ready. Edit again or start over.");
        assertEquals(1, preview.square.turns);
        assertEquals(0, color(render(preview), 14, 14));

        dialog = (AlertDialog)open(root, "edit");
        dialog.getButton(AlertDialog.BUTTON_NEGATIVE).performClick();
        frames(3);
        displayed(root, "Cancelled. Your badge is unchanged.");
        displayed(root, "480 × 480 px");
        assertEquals(1, preview.square.turns);
        tap(root, "reset");
        displayed(root, "Original");
        displayed(root, "Crop badge");
        assertEquals(0xfffcd55a, color(render(preview), 14, 14));
        assertEquals(960, preview.square.width);
        assertEquals(0, preview.square.turns);
        assertNull(Badge.Square.decode("v1/another-session/0/0/960/0"));
    }
}
