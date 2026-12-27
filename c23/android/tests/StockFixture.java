package dev.exact.c23;

import android.graphics.Bitmap;
import android.graphics.drawable.BitmapDrawable;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import java.util.concurrent.atomic.AtomicReference;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;

import static android.Manifest.permission.CAMERA;
import static android.content.pm.PackageManager.PERMISSION_DENIED;
import static android.content.pm.PackageManager.PERMISSION_GRANTED;
import static dev.exact.c23.Widgets.*;
import static java.nio.charset.StandardCharsets.UTF_8;
import static org.junit.Assert.*;

final class StockFixture {
    private static Stock.Label current(View view) {
        if (view.getVisibility() != View.VISIBLE) return null;
        if (view instanceof Stock.Label) return (Stock.Label)view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i = 0; i < group.getChildCount(); i++) {
                Stock.Label result = current(group.getChildAt(i));
                if (result != null) return result;
            }
        }
        return null;
    }

    private static String scan(Stock stock, Bitmap qr) {
        int w = qr.getWidth(), h = qr.getHeight();
        assertEquals(384, w);
        assertEquals(384, h);
        int[] pixels = new int[w * h];
        byte[] y = new byte[w * h];
        qr.getPixels(pixels, 0, w, 0, 0, w, h);
        for (int i = 0; i < pixels.length; i++) y[i] = (byte)pixels[i];
        return stock.codes.decode(y, w, h);
    }

    static void exercise(Main main, View root) throws Exception {
        Stock stock = main.stock;
        assertNotNull(stock);
        var clipboard = new AtomicReference<String>();
        var lens = new AtomicReference<Stock.Result>();
        stock.copy = clipboard::set;
        stock.scanner = (frame, result) -> {
            assertEquals("Product scanner", frame.getContentDescription());
            assertNull(lens.getAndSet(result));
            return () -> lens.set(null);
        };
        ShadowActivity permissions = Shadow.extract(main);
        assertNull(permissions.getLastRequestedPermission());
        assertFalse(stock.file.getBaseFile().exists());
        resize((View)root.getParent(), 402, 920);
        Stock.Label sample = current(root);
        assertEquals(dp(root, 154), sample.getWidth());
        String item = scan(stock, ((BitmapDrawable)sample.getDrawable()).getBitmap());
        assertEquals("LIME-42", item);
        tap(root, "scan");
        var ask = permissions.getLastRequestedPermission();
        assertArrayEquals(new String[]{CAMERA}, ask.requestedPermissions);
        main.onRequestPermissionsResult(Stock.REQUEST, ask.requestedPermissions, new int[]{PERMISSION_DENIED});
        assertNull(lens.get());
        assertEquals("Camera unavailable. Enter a code instead.", label(root, "notice"));
        tap(root, "sample");
        assertEquals(item, label(root, "selected"));
        assertEquals("1", label(root, "quantity"));
        assertEquals("[[\"LIME-42\",1]]", new String(stock.file.readFully(), UTF_8));
        permissions.grantPermissions(CAMERA);
        assertEquals(PERMISSION_GRANTED, main.checkSelfPermission(CAMERA));
        tap(root, "scan");
        assertEquals("Point at a product code", label(root, "notice"));
        var capture = lens.get();
        capture.report(Stock.SCANNED, item);
        capture.report(Stock.SCANNED, item);
        frames(3);
        assertNull(lens.get());
        assertNull(root.findViewWithTag("stop"));
        assertEquals("2", label(root, "quantity"));
        assertEquals("Total units · 2", label(root, "total"));
        assertNull(clipboard.get());
        tap(root, "copy");
        assertEquals(item, clipboard.get());
        assertEquals("Label copied", label(root, "notice"));
        tap(root, "less");
        assertEquals("1", label(root, "quantity"));
        tap(root, "more");
        assertEquals("2", label(root, "quantity"));

        tap(root, "scan");
        var stopped = lens.get();
        tap(root, "stop");
        stopped.report(Stock.SCANNED, "ignored");
        frames(3);
        assertNull(lens.get());
        assertEquals("Scanner closed", label(root, "notice"));
        tap(root, "scan");
        lens.get().report(Stock.UNAVAILABLE, "No camera");
        frames(3);
        assertNull(lens.get());
        assertEquals("No camera", label(root, "notice"));
        EditText field = root.findViewWithTag("code");
        field.setText("a+b");
        tap(root, "add");
        assertEquals("Use 1–48 letters, digits, dots, underscores or dashes.", label(root, "notice"));
        assertEquals("[[\"LIME-42\",2]]", new String(stock.file.readFully(), UTF_8));
        field.setText("  A.4   ");
        tap(root, "add");
        assertEquals("A.4", label(root, "selected"));
        assertEquals("A.4", scan(stock, ((BitmapDrawable)current(root).getDrawable()).getBitmap()));
        assertEquals("Total units · 3", label(root, "total"));

        assertEquals("[[\"A.4\",1],[\"LIME-42\",2]]", new String(stock.file.readFully(), UTF_8));
        tap(root, "list");
        assertEquals("A.4  ·  1\nLIME-42  ·  2", label(root, "summary"));
        assertTrue(ModernFixture.displayed(root, "Done").performClick());
        tap(root, "sample");
        for (int i = 0; i < 3; i++) tap(root, "less");
        assertEquals("Total units · 1", label(root, "total"));
        assertEquals("[[\"A.4\",1]]", new String(stock.file.readFully(), UTF_8));
    }
}
