package dev.exact.c23;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Bitmap;
import android.graphics.drawable.BitmapDrawable;
import android.net.Uri;
import android.os.SystemClock;
import android.util.Base64;
import android.view.KeyEvent;
import android.view.View;
import android.widget.EditText;
import android.widget.ImageView;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import org.json.JSONArray;
import org.json.JSONObject;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import org.robolectric.shadows.ShadowContentResolver;
import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.LoopbackFixture.await;
import static org.junit.Assert.*;

final class ChatHistoryFixture {
    private static byte[] conversation() throws Exception {
        Bitmap bitmap = Bitmap.createBitmap(3,2,Bitmap.Config.ARGB_8888);
        bitmap.eraseColor(0xff0099cc);
        var png = new ByteArrayOutputStream();
        assertTrue(bitmap.compress(Bitmap.CompressFormat.PNG,100,png));
        String image = Base64.encodeToString(png.toByteArray(), Base64.NO_WRAP);
        JSONArray rows = new JSONArray();
        rows.put(new JSONObject().put("role","user").put("content","Tea?")
                .put("images",new JSONArray().put(image)));
        rows.put(new JSONObject().put("role","assistant").put("content",
                "**Cedar** tea.\n" + "Another line.\n".repeat(55) + "More cedar!"));
        for (int i=3; i<=40; i++)
            rows.put(new JSONObject().put("role","user").put("content","Item " + i));
        String data = new JSONObject().put("messages", rows).toString();
        return data.getBytes(StandardCharsets.UTF_8);
    }

    private static void key(Main main, int code, int modifiers) {
        long now = SystemClock.uptimeMillis();
        KeyEvent event = new KeyEvent(now,now,KeyEvent.ACTION_DOWN,code,0,modifiers);
        assertTrue("key " + KeyEvent.keyCodeToString(code), main.dispatchKeyEvent(event));
    }

    private static void open(ShadowActivity host) {
        var picker = host.getNextStartedActivityForResult();
        assertNotNull(picker);
        assertEquals(ChatHistory.OPEN, picker.requestCode);
        assertEquals(Intent.ACTION_OPEN_DOCUMENT, picker.intent.getAction());
        assertEquals("application/json", picker.intent.getType());
    }

    static void exercise(Main main, View root) throws Exception {
        ShadowActivity host = Shadow.extract(main);
        ShadowContentResolver resolver = Shadow.extract(main.getContentResolver());
        View page = (View)root.getParent();
        assertEquals("Chat history", main.getTitle());
        open(host);
        main.onActivityResult(ChatHistory.OPEN,Activity.RESULT_CANCELED,null);
        assertNotNull(root.findViewWithTag("failed"));
        tap(root,"retry");
        open(host);
        Uri sample=Uri.parse("content://fixture/chat.json");
        resolver.registerInputStream(sample,new ByteArrayInputStream(conversation()));
        main.onActivityResult(ChatHistory.OPEN,Activity.RESULT_OK,new Intent().setData(sample));
        await(() -> root.findViewWithTag("timeline") != null || root.findViewWithTag("error") != null);
        assertNull(root.findViewWithTag("error"));
        resize(page, 1000, 760);
        assertEquals("You",label(root,"author"));
        assertEquals("Tea?",label(root,"body"));
        Lists timeline = root.findViewWithTag("timeline");
        assertTrue(timeline.getWidth() > dp(root,200) && timeline.getWidth() < dp(root,400));
        assertTrue(timeline.rows.getChildCount() > 0 && timeline.rows.getChildCount() < 40);
        tap(root,"choose-1");
        assertEquals("Assistant",label(root,"author"));
        tap(root,"format-reply");
        assertTrue(label(root,"body").startsWith("Cedar tea."));
        tap(root,"format-reply");
        key(main,KeyEvent.KEYCODE_D,KeyEvent.META_CTRL_ON);
        tap(root,"stars");
        assertNotNull(root.findViewWithTag("save-stars"));
        assertEquals("Assistant",label(root,"author"));
        tap(root,"save-stars");
        var save = host.getNextStartedActivityForResult();
        assertEquals(DocumentSave.SAVE,save.requestCode);
        assertEquals("Starred.md",save.intent.getStringExtra(Intent.EXTRA_TITLE));
        ByteArrayOutputStream stars = new ByteArrayOutputStream();
        Uri target = Uri.parse("content://fixture/note.md");
        resolver.registerOutputStream(target,stars);
        main.onActivityResult(DocumentSave.SAVE,Activity.RESULT_OK,new Intent().setData(target));
        await(() -> stars.size() > 0);
        assertTrue(stars.toString("UTF-8").contains("**Cedar** tea."));
        tap(root,"stars");

        key(main,KeyEvent.KEYCODE_F,KeyEvent.META_CTRL_ON);
        EditText search = root.findViewWithTag("search");
        assertTrue(search.isFocused());
        search.setText("cedar");
        assertEquals("1 of 2",label(root,"hit-count"));
        key(main,KeyEvent.KEYCODE_F3,0);
        assertEquals("2 of 2",label(root,"hit-count"));
        tap(root,"read-here");
        frames(4);
        resize(page, 1000,760);
        Lists lines = root.findViewWithTag("detail");
        assertTrue(lines.port.getScrollY() > 0);
        assertEquals("More cedar!",label(root,"matched-line"));
        tap(root,"context");
        assertEquals("In context",label(root,"matches"));
        tap(root,"context");
        search.setText("");
        key(main,KeyEvent.KEYCODE_MOVE_END,0);
        resize(page,1000,760);
        assertEquals("Item 40",label(root,"body"));
        assertNotNull(root.findViewWithTag("choose-39"));
        key(main,KeyEvent.KEYCODE_MOVE_HOME,0);
        key(main,KeyEvent.KEYCODE_R,KeyEvent.META_CTRL_ON);
        resize(page,1000,760);
        assertEquals("Tea?",label(root,"text-1"));
        tap(root,"details-1");
        key(main,KeyEvent.KEYCODE_DPAD_RIGHT,0);
        ImageView image = root.findViewWithTag("photo");
        assertNotNull(image);
        await(() -> image.getDrawable() != null);
        Bitmap inline = ((BitmapDrawable)image.getDrawable()).getBitmap();
        assertEquals(0xff0099cc,inline.getPixel(1,1));
        assertEquals("3 × 2",label(root,"dimensions"));
        tap(root,"size");
        assertNull(root.findViewWithTag("timeline"));
        key(main,KeyEvent.KEYCODE_ESCAPE,0);
        assertNotNull(root.findViewWithTag("timeline"));
        key(main,KeyEvent.KEYCODE_ESCAPE,0);
        resize(page,392,812);
        assertTrue(root.findViewWithTag("body").getWidth() > 0);
        assertEquals("Tea?",label(root,"body"));
    }
}
