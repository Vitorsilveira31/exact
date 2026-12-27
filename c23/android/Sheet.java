package dev.exact.c23;

import android.app.Activity;
import android.content.ContentResolver;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.widget.Button;
import android.widget.EditText;
import android.widget.Toast;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.function.Consumer;
import org.json.JSONException;
import org.json.JSONObject;
import static dev.exact.c23.Native.decode;

/** C owns the document and edits. The bundled calculator receives a
 * snapshot of its arguments and can only return a JSON value. */
final class Sheet {
    interface Engine {
        void run(int slot,byte[] args,Consumer<byte[]> done);
        void destroy();
    }

    private final Main main;
    private final View[] views;
    private final Engine engine;
    private final Forma style;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private boolean busy,destroyed;
    private Thread reader;

    Sheet(Main main,View[] views,Forma style,Engine mock) {
        this.main=main;
        this.views=views;
        this.style=style;
        engine=mock!=null ? mock : new SheetEngine(main);
    }

    static byte[] document(InputStream input, boolean csv) throws IOException,JSONException {
        ByteArrayOutputStream out=new ByteArrayOutputStream();
        byte[] buffer=new byte[8192];
        for (;;) {
            int n=input.read(buffer,0,Math.min(buffer.length,65537-out.size()));
            if (n<0) break;
            if (n<=0 || n>65536-out.size()) throw new IOException("Table exceeds 64 KiB");
            out.write(buffer,0,n);
        }
        String text=StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(out.toByteArray())).toString();
        if (text.indexOf('\0')!=-1) throw new IOException("Expected plain text");
        return new JSONObject().put("text",text).put("csv",csv).toString().getBytes(StandardCharsets.UTF_8);
    }

    private byte[] read(Intent intent) throws IOException,JSONException {
        Uri uri=intent.getData();
        String type=intent.getType();
        boolean csv="text/csv".equals(type);
        if (uri==null || !ContentResolver.SCHEME_CONTENT.equals(uri.getScheme()) ||
                !csv && !"text/tab-separated-values".equals(type) ||
                (intent.getFlags()&Intent.FLAG_GRANT_READ_URI_PERMISSION)==0 ||
                main.checkUriPermission(uri,Process.myPid(),Process.myUid(),Intent.FLAG_GRANT_READ_URI_PERMISSION)
                        !=PackageManager.PERMISSION_GRANTED) throw new IOException("Expected a granted table");
        try (var stream=main.getContentResolver().openInputStream(uri)) {
            if (stream==null) throw new IOException("Unavailable document");
            return document(stream,csv);
        }
    }

    private void finish(int slot,int token,byte[] result) {
        if (destroyed) return;
        reader=null;
        busy=false;
        if (Native.sheetReply(slot,token,result)!=0) main.refreshRows();
        else if (Native.sheetToken(slot)!=token) sync();
    }

    void sync() {
        if (busy || destroyed) return;
        for (int i=0;i<3;i++) {
            int slot=i,token=Native.sheetToken(i);
            if (token<=0) continue;
            busy=true;
            Consumer<byte[]> done=result -> ui.post(() -> finish(slot,token,result));
            Intent intent=main.getIntent();
            if (slot==0 && intent!=null && Intent.ACTION_VIEW.equals(intent.getAction())) {
                reader=new Thread(() -> {
                    try { done.accept(read(intent)); }
                    catch (IOException | JSONException | RuntimeException unreadable) {done.accept(null);}
                },"Exact table import");
                reader.start();
            } else engine.run(slot,Native.sheetArgs(slot),done);
            return;
        }
    }

    void destroy() {
        destroyed=true;
        if (reader!=null) reader.interrupt();
        engine.destroy();
    }

    void closeRequest() {
        Native.event(0,131072,null);
        if (Native.prevented()) main.refreshRows();
        else main.finish();
    }

    void incoming(Intent intent) {
        if (Intent.ACTION_VIEW.equals(intent.getAction()))
            Toast.makeText(main,"Close the current sheet before opening a new file.",Toast.LENGTH_LONG).show();
    }

    void prepare(int i,View view) {
        if (view instanceof Button && "none".equals(style.prop(i,"appearance"))) {
            Button b=(Button)view;
            b.setAllCaps(false);
            b.setPadding(0,0,0,0);
            b.setMinHeight(0);
            b.setMinWidth(0);
            b.setGravity(Gravity.CENTER);
        }
    }

    boolean effect(String kind,JSONObject args) throws JSONException {
        switch (kind) {
            case "scrollIntoView":
                for (int i=0;i<views.length;i++) {
                    if (views[i] instanceof Lists && args.optString("id").equals(decode(Native.domId(i))))
                        ((Lists)views[i]).scrollIntoView(args.optString("key"),args.optString("block"),0);
                }
                return true;
            case "setRangeText":
                String id=args.getString("id");
                EditText draft=views[0].findViewWithTag(id);
                if (draft!=null) {
                    int start=Math.max(0,Math.min(draft.length(),args.optInt("start")));
                    int end=Math.max(start,Math.min(draft.length(),args.optInt("end")));
                    String text=args.getString("text");
                    draft.requestFocus();
                    // The same TextWatcher as an IME edit delivers ex_input.
                    draft.getText().replace(start,end,text);
                    draft.setSelection(Math.min(draft.length(),start+text.length()));
                }
                return true;
            case "close":
                main.finish();
                return true;
            default:
                return false;
        }
    }

    boolean shortcut(KeyEvent event) {
        if (event.getAction()!=KeyEvent.ACTION_DOWN) return false;
        View draft=views[0].findViewWithTag("draft");
        if (event.getKeyCode()==KeyEvent.KEYCODE_ENTER && event.isCtrlPressed()
                && event.getRepeatCount()==0 && draft!=null && draft.isFocused()) {
            for (int i=0;i<views.length;i++)
                if (views[i]!=null && Native.visible(i)!=0 && Native.disabled(i)==0
                        && "commit".equals(decode(Native.domId(i)))) return views[i].performClick();
        }
        return Playlist.shortcut(main,views,style,event,true);
    }
}
