package dev.exact.c23;

import android.app.Dialog;
import android.os.SystemClock;
import android.view.KeyEvent;
import android.view.View;
import android.widget.EditText;
import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.util.Arrays;
import org.json.JSONObject;
import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.LoopbackFixture.await;
import static org.junit.Assert.*;

/** Robolectric supplies an isolated no-backup directory for this application. */
final class FieldbookFixture {
    private static void edit(View root,String id,String value) {
        EditText text=root.findViewWithTag(id);
        assertNotNull(id,text);
        text.setText(value);
    }

    private static byte[] persisted(Main main) throws Exception {
        File file=Fieldbook.path(main);
        byte[] expected=Native.bookData();
        await(() -> {
            try { return Arrays.equals(expected,Files.readAllBytes(file.toPath())); }
            catch (IOException unavailable) { return false; }
        });
        return Files.readAllBytes(file.toPath());
    }

    private static void shortcut(Main main,int code) {
        long now=SystemClock.uptimeMillis();
        assertTrue(main.dispatchKeyEvent(new KeyEvent(now,now,KeyEvent.ACTION_DOWN,code,0,KeyEvent.META_CTRL_ON)));
    }

    static void exercise(Main main,View root) throws Exception {
        assertTrue(Native.fieldbook());
        resize(root,1240,840);
        assertNotNull(root.findViewWithTag("empty-list"));
        assertNotNull(root.findViewWithTag("empty-editor"));
        assertFalse(root.findViewWithTag("new-window").isEnabled());
        assertFalse(Native.bookRestore(new byte[1048577]));
        main.onWindowFocusChanged(false);
        main.onWindowFocusChanged(true);
        Dialog sheet=open(root,"new-note-btn");
        View form=sheet.getWindow().getDecorView();
        edit(form,"sheet-title-input","Draft 1");
        edit(form,"sheet-tags-input","test");
        tap(form,"sheet-create");
        resize(root,1240,840);
        assertFalse(sheet.isShowing());
        assertFalse(Native.bookDirty());
        assertEquals("Draft 1",label(root,"editor-title"));
        View first=root.findViewWithTag("note-row-1");
        assertNotNull(first);
        assertTrue(first.getHeight()>0);
        assertTrue(root.findViewWithTag("editor-body").getHeight()>0);
        assertTrue(root.findViewWithTag("assign-folder-work").getWidth()>0);
        String body="# Bun chá\n**Hello**\n"+"text ".repeat(1100);
        edit(root,"editor-body",body);
        assertTrue(Native.bookDirty());
        byte[] checkpoint=persisted(main);
        assertEquals(body,new JSONObject(Native.decode(checkpoint)).getJSONObject("draft").getString("body"));
        assertFalse(Native.bookRestore(checkpoint));
        assertTrue(root.findViewWithTag("save-note").isEnabled());
        shortcut(main,KeyEvent.KEYCODE_S);
        assertFalse(Native.bookDirty());
        assertTrue(Native.bookRestore(checkpoint));
        main.onWindowFocusChanged(true);
        assertTrue(Native.bookDirty());
        assertEquals(body,label(root,"editor-body"));
        tap(root,"save-note");
        assertFalse(Native.bookDirty());
        tap(root,"preview-btn");
        assertTrue(label(root,"markdown-preview").startsWith("Bun chá\nHello"));
        assertFalse(root.findViewWithTag("markdown-preview") instanceof EditText);
        tap(root,"preview-btn");
        edit(root,"editor-title","Revert this");
        tap(root,"revert-note");
        assertEquals("Draft 1",label(root,"editor-title"));
        tap(root,"pin-btn");
        frames(72);
        assertFalse(Native.bookDirty());
        tap(root,"folder-pinned");
        tap(root,"duplicate-btn");
        resize(root,1240,840);
        assertEquals("Draft 1 (Copy)",label(root,"editor-title"));
        tap(root,"note-row-1");
        assertEquals("Draft 1",label(root,"editor-title"));
        tap(root,"folder-all");
        resize(root,1240,840);
        JSONObject state=new JSONObject(Native.decode(persisted(main)));
        int copyId=state.getJSONArray("notes").getJSONObject(1).getInt("id");
        tap(root,"note-row-"+copyId);
        assertEquals("Draft 1 (Copy)",label(root,"editor-title"));
        tap(open(root,"delete-btn").getWindow().getDecorView(),"delete-cancel");
        tap(open(root,"delete-btn").getWindow().getDecorView(),"delete-confirm-btn");
        assertFalse(Native.decode(persisted(main)).contains("(Copy)"));
        edit(root,"search-input","unrelated");
        assertNotNull(root.findViewWithTag("empty-list"));
        tap(root,"clear-search");
        assertEquals("25:00",label(root,"timer-display"));
        tap(root,"timer-toggle");
        frames(63);
        assertEquals("24:59",label(root,"timer-display"));
        tap(root,"timer-reset");
        tap(root,"mode-short");
        assertEquals("05:00",label(root,"timer-display"));
        resize(root,410,800);
        assertTrue(root.findViewWithTag("fieldbook-root").canScrollHorizontally(1)
                || root.findViewWithTag("fieldbook-root").canScrollHorizontally(-1));
        assertTrue(root.findViewWithTag("editor-pane").getWidth()>0);
    }
}
