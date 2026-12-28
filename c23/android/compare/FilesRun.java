package dev.exact.c23;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.provider.DocumentsContract;
import android.provider.DocumentsContract.Document;
import android.view.View;
import java.io.ByteArrayInputStream;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import org.robolectric.shadow.api.Shadow;
import org.robolectric.shadows.ShadowActivity;

import static dev.exact.c23.LoopbackFixture.await;
import static dev.exact.c23.Widgets.label;
import static dev.exact.c23.Widgets.tap;
import static org.junit.Assert.*;

/** Supply the comparison documents through the normal Android tree picker path. */
final class FilesRun implements DocumentTree.Access {
    interface Capture {
        void capture(String phase, String label) throws Exception;
    }

    private static final Uri TREE = Uri.parse("content://fixture.documents/tree/root");
    private static final String CONTENT = "Hello from Files.";
    private static final byte[] TEXT = CONTENT.getBytes(StandardCharsets.UTF_8);
    private int reads;

    @Override public Cursor query(Uri uri, String[] columns) {
        MatrixCursor cursor = new MatrixCursor(columns);
        if (uri.equals(DocumentsContract.buildDocumentUriUsingTree(TREE, "root"))) {
            cursor.addRow(new Object[]{"Demo"});
        } else if (uri.equals(DocumentsContract.buildChildDocumentsUriUsingTree(TREE, "root"))) {
            cursor.addRow(new Object[]{"f1", "Alpha.txt", "text/plain", TEXT.length, 0, 0});
            cursor.addRow(new Object[]{"f2", "Books", Document.MIME_TYPE_DIR, 0, 0, 0});
            cursor.addRow(new Object[]{"f3", "Notes.csv", "text/csv", 2048, 0, 0});
        } else {
            throw new IllegalArgumentException("Unexpected document query " + uri);
        }
        return cursor;
    }

    @Override public InputStream open(Uri uri) {
        if (!uri.equals(DocumentsContract.buildDocumentUriUsingTree(TREE, "f1")))
            throw new IllegalArgumentException("Unexpected document read " + uri);
        reads++;
        return new ByteArrayInputStream(TEXT);
    }

    static void exercise(Main main, View root, Capture capture) throws Exception {
        FilesRun provider = new FilesRun();
        main.files.provider = provider;
        ShadowActivity host = Shadow.extract(main);
        var pending = host.getNextStartedActivityForResult();
        assertNotNull(pending);
        assertEquals(FileBrowser.OPEN, pending.requestCode);
        assertEquals(Intent.ACTION_OPEN_DOCUMENT_TREE, pending.intent.getAction());
        assertTrue(pending.intent.getBooleanExtra(Intent.EXTRA_LOCAL_ONLY, false));
        assertEquals(Intent.FLAG_GRANT_READ_URI_PERMISSION, pending.intent.getFlags());
        capture.capture("initial", "Opening folder…");

        main.onActivityResult(FileBrowser.OPEN, Activity.RESULT_OK, new Intent().setData(TREE));
        await(() -> Native.filesToken(0) == 0);
        capture.capture("loaded", "Alpha.txt");
        assertEquals("Demo — Files", main.getTitle());
        assertEquals("Alpha.txt", label(root, "entry-0"));
        assertEquals("17 B", label(root, "size-0"));
        assertEquals("Books", label(root, "entry-1"));
        assertEquals("Notes.csv", label(root, "entry-2"));
        assertEquals("2 KiB", label(root, "size-2"));

        tap(root, "open-0");
        capture.capture("selected", "Preview");
        assertEquals(0, provider.reads);
        tap(root, "preview");
        await(() -> Native.filesToken(1) == 0);
        capture.capture("preview", CONTENT);
        assertEquals(CONTENT, label(root, "content"));
        assertEquals(1, provider.reads);
    }
}
