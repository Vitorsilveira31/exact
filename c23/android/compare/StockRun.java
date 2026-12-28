package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.drawable.BitmapDrawable;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;

import static android.Manifest.permission.CAMERA;
import static android.content.pm.PackageManager.PERMISSION_DENIED;
import static dev.exact.c23.Widgets.label;
import static org.junit.Assert.*;

/** Stocktake's empty inventory and manual entry, before any permission or storage request. */
final class StockRun {
    private static Stock.Label sample(View view) {
        if (view.getVisibility() != View.VISIBLE) return null;
        if (view instanceof Stock.Label) return (Stock.Label)view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); ++i) {
                Stock.Label found = sample(group.getChildAt(i));
                if (found != null) return found;
            }
        }
        return null;
    }

    private static void checkLabel(Stock stock, View root) {
        Stock.Label label = sample(root);
        assertNotNull(label);
        assertEquals(154, label.getWidth());
        assertEquals(154, label.getHeight());
        Bitmap bitmap = ((BitmapDrawable)label.getDrawable()).getBitmap();
        int w = bitmap.getWidth(), h = bitmap.getHeight();
        assertEquals(384, w);
        assertEquals(384, h);
        // The preview is monochrome, so one color channel gives the luminance plane.
        int[] pixels = new int[w * h];
        bitmap.getPixels(pixels, 0, w, 0, 0, w, h);
        byte[] plane = new byte[pixels.length];
        for (int i = 0; i < pixels.length; ++i) plane[i] = (byte)pixels[i];
        assertEquals("LIME-42", stock.codes.decode(plane, w, h));
    }

    static void exercise(Main main, View root, FilesRun.Capture capture) throws Exception {
        Stock stock = main.stock;
        assertNotNull(stock);
        stock.scanner = (frame, result) -> { throw new AssertionError("Unexpected scanner start"); };
        stock.copy = text -> { throw new AssertionError("Unexpected clipboard access"); };
        ShadowActivity activity = Shadow.extract(main);
        EditText field = root.findViewWithTag("code");
        assertNotNull(field);
        int node = 0;
        while (node < Native.count() && !"code".equals(Native.decode(Native.id(node)))) ++node;
        assertTrue("Missing Contract code field", node < Native.count());

        for (String value : new String[]{"", "A.4"}) {
            if (!value.isEmpty()) field.setText(value);
            assertEquals(value, field.getText().toString());
            assertEquals(value, Native.decode(Native.text(node)));
            assertEquals("Enter a product code or scan a label.", label(root, "notice"));
            assertEquals(PERMISSION_DENIED, main.checkSelfPermission(CAMERA));
            assertNull(activity.getLastRequestedPermission());
            assertFalse(stock.file.getBaseFile().exists());
            capture.capture(value.isEmpty() ? "initial" : "typed", "Try LIME-42");
            checkLabel(stock, root);
        }
    }
}
