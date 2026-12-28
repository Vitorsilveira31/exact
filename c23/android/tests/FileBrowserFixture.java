package dev.exact.c23;

import android.app.Activity;
import android.content.ClipboardManager;
import android.content.Intent;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.graphics.Bitmap;
import android.net.Uri;
import android.os.SystemClock;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.EditText;
import android.widget.ImageView;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.Locale;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;
import static dev.exact.c23.Widgets.*;
import static dev.exact.c23.LoopbackFixture.await;
import static org.junit.Assert.*;

/** All metadata and byte streams originate in this in-memory provider. */
final class FileBrowserFixture implements DocumentTree.Access {
    private static final Uri ROOT=Uri.parse("content://fixture.documents/tree/root");
    private static final String CONTENT="# Alpha\nBun chá\nMore\nBUN CHÁ";
    private int reads;
    private boolean bad;

    public Cursor query(Uri uri,String[] columns) {
        MatrixCursor cursor=new MatrixCursor(columns);
        if (!uri.toString().startsWith(ROOT+"/document/")) bad=true;
        String id=DocumentsContract.getDocumentId(uri);
        if (columns.length==1) cursor.addRow(new Object[]{"Demo"});
        else if (id.equals("root")) {
            cursor.addRow(new Object[]{"PNG","Cats.png","image/png",180,1709164800000L,0});
            cursor.addRow(new Object[]{"A","Alpha.md","text/markdown",2048,0,0});
            cursor.addRow(new Object[]{"BOOK","Books",Document.MIME_TYPE_DIR,0,0,0});
            cursor.addRow(new Object[]{"HUGE","Huge.txt","text/plain",13000,0,0});
            cursor.addRow(new Object[]{"VIRTUAL","external.txt","text/plain",30,0,Document.FLAG_VIRTUAL_DOCUMENT});
            cursor.addRow(new Object[]{"ESCAPE","../unrelated.md","text/markdown",45,0,0});
            for (int j=0;j<130;j++) cursor.addRow(new Object[]{
                    "data"+j,String.format(Locale.US,"z%03d.csv",j),"text/csv",10,0,0});
        } else if (id.equals("BOOK")) {
            cursor.addRow(new Object[]{"B","New.txt","text/plain",3,0,0});
        } else bad=true;
        return cursor;
    }

    public InputStream open(Uri uri) {
        if (!uri.toString().startsWith(ROOT+"/document/")) bad=true;
        reads++;
        String id=DocumentsContract.getDocumentId(uri);
        if (id.equals("A")) return new ByteArrayInputStream(CONTENT.getBytes(StandardCharsets.UTF_8));
        if (id.equals("PNG")) {
            Bitmap bitmap=Bitmap.createBitmap(32,28,Bitmap.Config.ARGB_8888);
            bitmap.eraseColor(0xff227744);
            ByteArrayOutputStream output=new ByteArrayOutputStream();
            bitmap.compress(Bitmap.CompressFormat.PNG,100,output);
            bitmap.recycle();
            return new ByteArrayInputStream(output.toByteArray());
        }
        bad=true;
        return null;
    }

    private static void layout(View root) {resize(root,980,830);}
    private static void ready(View root,int slot) throws Exception {
        await(() -> Native.filesToken(slot)==0);
        layout(root);
    }

    private static void modified(View root,String tag,int flags) {
        View row=root.findViewWithTag(tag);
        long t=SystemClock.uptimeMillis();
        MotionEvent down=MotionEvent.obtain(t,t,MotionEvent.ACTION_DOWN,7,7,flags);
        MotionEvent cancel=MotionEvent.obtain(t,t,MotionEvent.ACTION_CANCEL,7,7,flags);
        row.dispatchTouchEvent(down);
        row.dispatchTouchEvent(cancel);
        down.recycle();
        cancel.recycle();
        tap(root,tag);
        layout(root);
    }

    private static void key(Main main,int code,int flags) {
        long t=SystemClock.uptimeMillis();
        assertTrue(main.dispatchKeyEvent(new KeyEvent(t,t,KeyEvent.ACTION_DOWN,code,0,flags)));
    }

    private static void picker(ShadowActivity host) {
        var pending=host.getNextStartedActivityForResult();
        assertNotNull(pending);
        assertEquals(FileBrowser.OPEN,pending.requestCode);
        assertEquals(Intent.ACTION_OPEN_DOCUMENT_TREE,pending.intent.getAction());
        assertTrue(pending.intent.getBooleanExtra(Intent.EXTRA_LOCAL_ONLY,false));
        assertEquals(Intent.FLAG_GRANT_READ_URI_PERMISSION,pending.intent.getFlags());
    }

    static void exercise(Main main,View root) throws Exception {
        FileBrowserFixture mock=new FileBrowserFixture();
        main.files.provider=mock;
        ShadowActivity host=Shadow.extract(main);
        picker(host);
        main.onActivityResult(FileBrowser.OPEN,Activity.RESULT_CANCELED,null);
        assertEquals(0,mock.reads);
        tap(root,"refresh");
        picker(host);
        main.onActivityResult(FileBrowser.OPEN,Activity.RESULT_OK,new Intent().setData(ROOT));
        ready(root,0);
        assertFalse(mock.bad);
        assertEquals(0,mock.reads);
        // A flexible search field shares its row with buttons sized in rem.
        float rem=android.util.TypedValue.applyDimension(android.util.TypedValue.COMPLEX_UNIT_SP,
                16,root.getResources().getDisplayMetrics());
        assertEquals(Math.round(4.25f*rem),root.findViewWithTag("home").getWidth());
        assertEquals(Math.round(5*rem),root.findViewWithTag("refresh").getWidth());
        assertEquals("Demo — Files",main.getTitle());
        assertEquals("Alpha.md",label(root,"entry-0"));
        assertEquals("2 KiB",label(root,"size-0"));
        assertEquals("Books",label(root,"entry-1"));
        tap(root,"open-0");
        layout(root);
        assertTrue(root.findViewWithTag("preview").isFocused());
        modified(root,"open-2",KeyEvent.META_SHIFT_ON);
        assertEquals("3 selected on this page",label(root,"range-count"));
        modified(root,"open-1",KeyEvent.META_CTRL_ON);
        assertEquals("2 selected on this page",label(root,"range-count"));
        tap(root,"copy-range");
        ClipboardManager clipboard=main.getSystemService(ClipboardManager.class);
        assertEquals("Alpha.md\nCats.png",clipboard.getPrimaryClip().getItemAt(0).getText().toString());
        tap(root,"clear-range");
        layout(root);
        tap(root,"open-1");
        ready(root,0);
        assertEquals("New.txt",label(root,"entry-0"));
        tap(root,"back");
        ready(root,0);
        tap(root,"open-0");
        tap(root,"preview");
        ready(root,1);
        assertEquals(CONTENT,label(root,"content"));
        tap(root,"expand");
        tap(root,"format");
        assertTrue(label(root,"content").startsWith("Alpha\n"));
        tap(root,"expand");

        EditText filter=root.findViewWithTag("filter");
        filter.setText("Bun chá");
        tap(root,"find-text");
        ready(root,0);
        assertEquals("2 · Bun chá",label(root,"line-0"));
        tap(root,"open-0");
        tap(root,"preview");
        ready(root,1);
        tap(root,"expand");
        layout(root);
        assertEquals("1 of 2 · Line 2",label(root,"match-position"));
        tap(root,"next-line");
        layout(root);
        assertEquals("2 of 2 · Line 4",label(root,"match-position"));
        assertEquals("BUN CHÁ",label(root,"reader-line-4"));
        tap(root,"expand");
        tap(root,"end-search");
        ready(root,0);
        filter.setText("");
        layout(root);

        tap(root,"open-2");
        tap(root,"preview");
        ready(root,2);
        ImageView picture=root.findViewWithTag("photo");
        await(() -> picture.getDrawable()!=null);
        assertEquals("32 × 28",label(root,"dimensions"));
        assertTrue(picture.getHeight()>0);
        tap(root,"expand");
        tap(root,"collapse");
        tap(root,"photos");
        layout(root);
        ImageView thumbnail=root.findViewWithTag("thumb-0");
        await(() -> thumbnail.getDrawable()!=null);
        assertTrue(thumbnail.getHeight()>0);
        key(main,KeyEvent.KEYCODE_ESCAPE,0);
        layout(root);
        if (root.findViewWithTag("entries")==null) key(main,KeyEvent.KEYCODE_ESCAPE,0);
        tap(root,"all-names");
        layout(root);
        assertEquals("Alpha.md",label(root,"name-0"));
        tap(root,"close-names");
        tap(root,"next");
        ready(root,0);
        assertNotNull(root.findViewWithTag("previous"));
        key(main,KeyEvent.KEYCODE_F,KeyEvent.META_CTRL_ON);
        assertTrue(filter.isFocused());
        assertFalse(mock.bad);
    }
}
