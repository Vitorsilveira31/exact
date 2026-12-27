package dev.exact.c23;

import android.app.Activity;
import android.content.ClipboardManager;
import android.content.Intent;
import android.net.Uri;
import android.os.SystemClock;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.EditText;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.function.Consumer;
import org.json.JSONArray;
import org.json.JSONObject;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowContentResolver;
import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.LoopbackFixture.await;
import static org.junit.Assert.*;

/** The fixture generator runs the same TypeScript bundle as the APK.
 * Replay its responses in place of Robolectric's inactive WebView. */
final class SheetFixture implements Sheet.Engine {
    private final JSONObject replies;
    private int sorts,calculations;

    SheetFixture() throws Exception {
        Path data=Path.of(System.getProperty("java.library.path"),"replies.json");
        replies=new JSONObject(Files.readString(data));
    }

    public void run(int slot,byte[] data,Consumer<byte[]> done) {
        try {
            JSONArray args=new JSONArray(Native.decode(data));
            String response;
            if (slot==0) {
                assertEquals(0,args.length());
                response="input";
            } else if (slot==2) {
                assertEquals("[[\"2\",\"1\"]]",args.toString());
                sorts++;
                response="order";
            } else {
                calculations++;
                assertEquals(5,args.length());
                assertEquals(replies.getJSONObject("input").getString("text"),args.getString(0));
                assertFalse(args.getBoolean(2));
                JSONArray edits=args.getJSONArray(1);
                response="initial";
                if (edits.length()>0) {
                    JSONObject change=edits.getJSONObject(0);
                    assertEquals(0,change.getInt("row"));
                    assertEquals(0,change.getInt("column"));
                    if (change.getString("fill").equals("sort")) {
                        response="sorted";
                        assertEquals(replies.getJSONObject("order").getString("ascending"),change.getString("text"));
                    } else {
                        response="edited";
                        assertEquals("=B1+3",change.getString("text"));
                    }
                }
            }
            done.accept(replies.getJSONObject(response).toString().getBytes(StandardCharsets.UTF_8));
        } catch (org.json.JSONException invalid) {
            throw new AssertionError(invalid);
        }
    }

    public void destroy() {}

    private static void ready(View root) throws Exception {
        await(() -> Native.sheetToken(0)==0 && Native.sheetToken(1)==0 && Native.sheetToken(2)==0);
        resize(root,1220,840);
    }

    private static void key(Main main,int code,int modifiers) {
        long t=SystemClock.uptimeMillis();
        assertTrue(main.dispatchKeyEvent(new KeyEvent(t,t,KeyEvent.ACTION_DOWN,code,0,modifiers)));
    }

    private static void extend(View root,String tag) {
        View cell=root.findViewWithTag(tag);
        long now=SystemClock.uptimeMillis();
        MotionEvent down=MotionEvent.obtain(now,now,MotionEvent.ACTION_DOWN,7,7,KeyEvent.META_SHIFT_ON);
        MotionEvent cancel=MotionEvent.obtain(now,now,MotionEvent.ACTION_CANCEL,7,7,KeyEvent.META_SHIFT_ON);
        cell.dispatchTouchEvent(down);
        cell.dispatchTouchEvent(cancel);
        down.recycle();
        cancel.recycle();
        tap(root,tag);
    }

    void exercise(Main main,View root) throws Exception {
        byte[] csv="a,b\n2,3".getBytes(StandardCharsets.UTF_8);
        assertTrue(new JSONObject(Native.decode(Sheet.document(new ByteArrayInputStream(csv),true))).getBoolean("csv"));
        try {
            Sheet.document(new ByteArrayInputStream(new byte[65537]),false);
            fail("Oversized table accepted");
        } catch (IOException expected) {}
        ready(root);
        assertTrue(calculations>0);
        assertEquals("2",label(root,"value-A1"));
        assertEquals("3",label(root,"value-B1"));
        assertTrue(root.findViewWithTag("A1").getWidth()>0);
        tap(root,"A1");
        ready(root);
        extend(root,"A2");
        ready(root);
        assertEquals("A1:A2",label(root,"range"));
        tap(root,"sort");
        ready(root);
        assertTrue(sorts>0);
        tap(root,"ascending");
        ready(root);
        assertEquals("1",label(root,"value-A1"));
        tap(root,"undo");
        ready(root);
        assertEquals("2",label(root,"value-A1"));

        tap(root,"A1");
        ready(root);
        tap(root,"edit-cell");
        ready(root);
        EditText draft=root.findViewWithTag("draft");
        assertEquals("2",draft.getText().toString());
        draft.requestFocus();
        draft.setText("=B1+3");
        assertTrue(draft.isFocused());
        key(main,KeyEvent.KEYCODE_ENTER,KeyEvent.META_CTRL_ON);
        ready(root);
        assertEquals("6",label(root,"value-A1"));
        assertEquals("Sheet — Unsaved changes",main.getTitle());
        tap(root,"toggle");
        ready(root);
        assertEquals("=B1+3",label(root,"value-A1"));
        tap(root,"toggle");
        tap(root,"undo");
        ready(root);
        tap(root,"redo");
        ready(root);
        tap(root,"A1");
        tap(root,"copy");
        ClipboardManager clipboard=main.getSystemService(ClipboardManager.class);
        assertEquals("6",clipboard.getPrimaryClip().getItemAt(0).getText().toString());
        tap(root,"export");
        ShadowActivity host=Shadow.extract(main);
        var save=host.getNextStartedActivityForResult();
        assertNotNull(save);
        assertEquals(Intent.ACTION_CREATE_DOCUMENT,save.intent.getAction());
        assertEquals("text/tab-separated-values",save.intent.getType());
        ShadowContentResolver resolver=Shadow.extract(main.getContentResolver());
        ByteArrayOutputStream output=new ByteArrayOutputStream();
        Uri destination=Uri.parse("content://fixture.documents/table");
        resolver.registerOutputStream(destination,output);
        main.onActivityResult(save.requestCode,Activity.RESULT_OK,new Intent().setData(destination));
        await(() -> output.size()>0);
        assertEquals("=B1+3\t3\n1\t1",output.toString("UTF-8"));
        main.onBackPressed();
        assertNotNull(root.findViewWithTag("keep"));
        tap(root,"keep");
        assertFalse(main.isFinishing());
        main.onBackPressed();
        tap(root,"discard");
        assertTrue(main.isFinishing());
    }
}
