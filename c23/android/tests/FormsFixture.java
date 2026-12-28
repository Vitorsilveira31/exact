package dev.exact.c23;

import android.app.Dialog;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.Spinner;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.BlockingQueue;
import org.robolectric.shadows.ShadowDialog;

import static dev.exact.c23.ModernFixture.displayed;
import static dev.exact.c23.Widgets.*;
import static org.junit.Assert.*;

final class FormsFixture extends LoopbackFixture {
    private static final String PENCILS = "{\"id\":1,\"title\":\"Pencils\",\"quantity\":3}";
    private static final String FOLDERS = "{\"id\":2,\"title\":\"Folders\",\"quantity\":5}";
    private static final String PENS = "{\"id\":1,\"title\":\"Pens\",\"quantity\":4}";

    private String respond(String expected, int status, String result) throws Exception {
        Peer peer = receive(43189);
        String request = peer.out.toString("UTF-8");
        String operation = request.substring(0, request.indexOf(" HTTP/1.1"));
        if (expected != null) assertEquals(expected, operation);
        String body = request.substring(request.indexOf("\r\n\r\n") + 4);
        if (operation.startsWith("PATCH ")) {
            assertTrue(request.contains("Content-Type: application/json\r\n"));
            assertTrue(request.contains("Content-Length: " + body.getBytes(StandardCharsets.UTF_8).length + "\r\n"));
            assertEquals("{\"id\":\"1\",\"title\":\"Pens\",\"quantity\":4}", body);
        } else {
            assertTrue(body.isEmpty());
            if (operation.equals("GET /api/items")) result = "[" + result + "," + FOLDERS + "]";
            else assertTrue(operation.matches("GET /api/items/[12]"));
        }
        peer.reply(status, result);
        return operation;
    }

    private void loaded() throws Exception {
        await(() -> Native.requestToken(0) == 0 && Native.requestToken(1) == 0 && Native.requestToken(2) == 0);
    }

    private static void choose(String choice) {
        Dialog dialog = ShadowDialog.getLatestDialog();
        assertTrue(dialog.isShowing());
        tap(dialog.getWindow().getDecorView(), choice);
        assertFalse(dialog.isShowing());
    }

    void exercise(Main main, View root, BlockingQueue<Reply> external) throws Exception {
        assertFalse(Forms.allowed("GET", "/api/items/1?target=other", new byte[0]));
        assertFalse(Forms.allowed("PATCH", "/api/items", PENS.getBytes(StandardCharsets.UTF_8)));
        respond("GET /api/items", 200, PENCILS);
        loaded();
        resize((View)root.getParent(), 402, 920);
        displayed(root, "Pencils");
        displayed(root, "Folders");
        assertTrue(root.findViewWithTag("items-pane").getHeight() > dp(root, 400));
        assertEquals(root.findViewWithTag("settings-tab").getWidth(), root.findViewWithTag("items-tab").getWidth(), 1);
        View settings = root.findViewWithTag("settings-tab");
        assertEquals(((View)settings.getParent()).getWidth(), settings.getRight(), 1);
        tap(root, "item-1");
        EditText title = root.findViewWithTag("title");
        EditText qty = root.findViewWithTag("quantity");
        assertNotNull(root.findViewWithTag("loading-item"));
        assertFalse(title.isFocusable());
        respond("GET /api/items/1", 200, PENCILS);
        loaded();
        assertTrue(title.isFocusable());
        assertEquals("Pencils", title.getText().toString());
        title.setText("  ");
        assertNotNull(root.findViewWithTag("title-error"));
        assertTrue(title.createAccessibilityNodeInfo().isContentInvalid());
        qty.setText("");
        assertNotNull(root.findViewWithTag("quantity-error"));
        assertFalse(root.findViewWithTag("save").isEnabled());
        title.setText("Pens");
        qty.setText("4");
        assertTrue(root.findViewWithTag("save").isEnabled());
        main.onBackPressed();
        choose("keep-editing");
        assertEquals("4", qty.getText().toString());
        qty.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertFalse(title.isEnabled());
        assertFalse(root.findViewWithTag("save").isEnabled());
        respond("PATCH /api/items/1", 409, "{}");
        String reconciled = respond(null, 200, PENCILS);
        assertNotEquals(reconciled, respond(null, 200, PENCILS));
        loaded();
        assertEquals("Pens", title.getText().toString());
        assertEquals("4", qty.getText().toString());
        assertTrue(title.isEnabled());
        assertNotNull(root.findViewWithTag("save-error"));
        tap(root, "save");
        respond("PATCH /api/items/1", 200, PENS);
        String first = respond(null, 200, PENS);
        assertNotEquals(first, respond(null, 200, PENS));
        loaded();
        assertNull(root.findViewWithTag("save-error"));
        assertEquals("Pens", title.getText().toString());
        title.setText("Unsaved");
        tap(root, "other-item");
        respond("GET /api/items/2", 200, FOLDERS);
        loaded();
        assertEquals("Folders", label(root, "title"));
        tap(root, "items-tab");
        choose("keep-stack");
        main.onBackPressed();
        respond("GET /api/items/1", 200, PENS);
        loaded();
        assertEquals("Unsaved", label(root, "title"));
        tap(root, "cancel");
        choose("discard-edits");
        assertNotNull(root.findViewWithTag("items-pane"));

        tap(root, "settings-tab");
        tap(root, "preference");
        resize((View)root.getParent(), 402, 920);
        CompoundButton toggle = root.findViewWithTag("reminders");
        assertEquals(toggle.getId(), root.findViewWithTag("reminders-title").getLabelFor());
        assertTrue(((View)toggle.getParent()).performClick());
        assertTrue(toggle.isChecked());
        Spinner selector = root.findViewWithTag("frequency");
        assertEquals("Daily", selector.getSelectedItem());
        selector.setSelection(1);
        resize((View)root.getParent(), 402, 920);
        frames(4);
        tap(root, "details");
        assertEquals("Reminders on", label(root, "status"));
        assertEquals("weekly", label(root, "interval"));
        main.onBackPressed();
        tap(root, "meaning");
        ((EditText)root.findViewWithTag("meaning-field")).setText("Things");
        tap(root, "save-meaning");
        assertEquals("Things", label(root, "summary-value"));
        assertEquals("Things", label(root, "meaning-value"));
        tap(root, "items-tab");
        displayed(root, "Quantity: 4");
        assertTrue(calls.isEmpty());
        assertTrue(external.isEmpty());
    }
}
