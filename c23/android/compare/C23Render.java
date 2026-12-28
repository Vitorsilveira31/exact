package dev.exact.c23;

import android.view.View;
import android.view.ViewGroup;
import android.view.WindowInsets;
import android.widget.ScrollView;
import android.widget.TextView;
import java.util.concurrent.BlockingQueue;
import java.util.concurrent.LinkedBlockingQueue;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;
import org.robolectric.annotation.GraphicsMode;

import static org.junit.Assert.*;
import static capture.SurfaceCapture.*;
import static dev.exact.c23.Widgets.*;

@RunWith(RobolectricTestRunner.class)
@Config(sdk = 35, manifest = Config.NONE, qualifiers = QUALIFIERS)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
public final class C23Render {
    private ScrollView page;
    private View root;

    private void visit(StringBuilder data, View view, int x, int y) {
        if (view.getVisibility()!=View.VISIBLE) return;
        x += view.getLeft(); y += view.getTop();
        String text = view instanceof TextView ? ((TextView)view).getText().toString() : "";
        String id = view.getTag() == null ? "" : view.getTag().toString();
        data.append(id).append('\t').append(text).append('\t').append(x).append('\t').append(y)
            .append('\t').append(view.getWidth()).append('\t').append(view.getHeight()).append('\n');
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i=0;i<group.getChildCount();i++) visit(data,group.getChildAt(i),x,y);
        }
    }

    private void capture(String phase, String label) throws Exception {
        page.dispatchApplyWindowInsets(new WindowInsets.Builder().build());
        layout(page);
        assertEquals(0,page.getPaddingLeft()+page.getPaddingTop()+page.getPaddingRight()+page.getPaddingBottom());
        ModernFixture.displayed(root,label);
        StringBuilder data = new StringBuilder();
        visit(data,root,0,0);
        draw(page,phase,data.toString());
    }

    @Test public void render() throws Exception {
        var controller = Robolectric.buildActivity(Main.class);
        BlockingQueue<Reply> requests = new LinkedBlockingQueue<>();
        Main main = controller.get();
        main.connections = url -> new Reply(url,requests);
        main.sockets = () -> { throw new AssertionError("unexpected socket"); };
        LoopbackFixture studio = new LoopbackFixture();
        if ("studio".equals(APP)) main.sockets = studio;
        controller.setup();
        try {
            ViewGroup content = main.findViewById(android.R.id.content);
            page = (ScrollView)content.getChildAt(0);
            root = page.getChildAt(0);
            if ("hello".equals(APP)) {
                capture("initial","Hello world");
            } else if ("apple-fields".equals(APP)) {
                capture("initial","Next");
                tap(root,"advance"); capture("full-name","Next");
                tap(root,"advance"); capture("empty","Next");
            } else if ("apple-list".equals(APP)) {
                Reply req = next(requests,"list.example");
                assertEquals("/rows/1",req.getURL().getPath());
                assertEquals("GET",req.getRequestMethod());
                assertNotNull(root.findViewWithTag("search"));
                capture("initial","0|2|false|0");
                tap(root,"close-search");
                assertNull(root.findViewWithTag("search"));
                capture("closed","0|2|false|0");
                var data = java.nio.file.Path.of(System.getProperty("listData"));
                req.reply(200,java.nio.file.Files.readString(data.resolve("page-1.json")));
                awaitTag(root,"row-1-0");
                capture("loaded","Amber 1.1");
                Lists rows = root.findViewWithTag("rows");
                for (int n = 2; n <= 4; n++) {
                    int top = 440 + (n - 2) * 40 * 44;
                    rows.port.scrollTo(0,top);
                    frames(2);
                    assertEquals(top,rows.port.getScrollY());
                    capture("loading-" + n,(n-1)*40 + "|" + n + "|false|" + (n-1));
                    req = next(requests,"list.example");
                    assertEquals("/rows/" + n,req.getURL().getPath());
                    assertEquals("GET",req.getRequestMethod());
                    req.reply(200,java.nio.file.Files.readString(data.resolve("page-" + n + ".json")));
                    awaitTag(root,"row-" + n + "-0");
                    capture("loaded-" + n,n*40 + "|" + (n+1) + "|" + (n == 4) + "|" + (n-1));
                }
                rows.port.scrollTo(0,6160);
                frames(2);
                capture("last","160|5|true|4");
                rows.port.scrollTo(0,0);
                frames(2);
                capture("returned","Amber 1.1");
                assertTrue(requests.isEmpty());
            } else if ("studio".equals(APP)) {
                var board = studio.receive(4740);
                assertTrue(board.out.toString("UTF-8").startsWith("GET /board HTTP/1.1"));
                capture("initial","Exact Studio");
                board.reply(200,BOARD);
                awaitTag(root,"select-notes");
                capture("board","Select");
                tap(root,"select-notes");
                var select = studio.receive(4740);
                assertTrue(select.out.toString("UTF-8").startsWith("POST /select/notes HTTP/1.1"));
                select.reply(409,"{}");
                awaitTag(root,"refused-message");
                capture("refused","select: HTTP 409 from http://127.0.0.1:4740");
                var refresh = studio.receive(4740);
                assertTrue(refresh.out.toString("UTF-8").startsWith("GET /board HTTP/1.1"));
                refresh.reply(200,BOARD.replace("\"live\":false","\"live\":true"));
                awaitTag(root,"deselect-notes");
                capture("updated","Deselect");
                assertTrue(studio.calls.isEmpty());
            } else if ("notes".equals(APP)) {
                Reply req = next(requests,"notes.example");
                assertEquals("/notes",req.getURL().getPath());
                assertEquals("GET",req.getRequestMethod());
                req.reply(503,"{}");
                awaitTag(root,"retry-list");
                capture("failed","Couldn’t load the notes list. Retry");
                tap(root,"retry-list");
                req = next(requests,"notes.example");
                assertEquals("/notes",req.getURL().getPath());
                assertEquals("GET",req.getRequestMethod());
                req.reply(200,java.nio.file.Files.readString(java.nio.file.Path.of(System.getProperty("notes"))));
                awaitTag(root,"row-1");
                capture("loaded","Groceries");
                tap(root,"row-1");
                req = next(requests,"notes.example");
                assertEquals("/notes/1",req.getURL().getPath());
                assertEquals("GET",req.getRequestMethod());
                assertEquals("",label(root,"title"));
                capture("pending-detail","Save");
                req.reply(503,"{}");
                awaitTag(root,"retry-detail");
                capture("failed-detail","Couldn’t load this note. Retry");
                tap(root,"retry-detail");
                req = next(requests,"notes.example");
                assertEquals("/notes/1",req.getURL().getPath());
                assertEquals("GET",req.getRequestMethod());
                capture("retrying-detail","Save");
                var file = java.nio.file.Path.of(System.getProperty("notes")).resolveSibling("note-1.json");
                req.reply(200,java.nio.file.Files.readString(file));
                LoopbackFixture.await(() -> "Groceries".equals(label(root,"title")));
                capture("detail","Groceries");
                main.onBackPressed(); capture("back","Groceries");
            } else if ("apple-alerts".equals(APP)) {
                capture("initial","Open alert");
                assertEquals("none|0",label(root,"state"));
                assertEquals("cancels:0",label(root,"cancels"));
                assertTrue(Native.dialog() < 0);
            } else {
                assertEquals("apple-tabs",APP);
                Reply req = next(requests,"products.example");
                assertEquals("/items",req.getURL().getPath());
                capture("initial","Products");
                tap(root,"pending"); capture("pending-detail","Product detail");
                tap(root,"cover"); capture("covered-detail","Covered products");
                tap(root,"uncover"); capture("uncovered-detail","Product detail");
                main.onBackPressed(); capture("pending-return","Products");
                assertNull(root.findViewWithTag("row-31"));
                req.reply(200,REPLY);
                awaitTag(root,"row-31");
                capture("loaded","Canvas bag");
                tap(root,"row-31"); capture("detail","Product detail");
                tap(root,"tab-search"); capture("search","Search products");
                tap(root,"tab-saved"); capture("saved","Saved products");
                tap(root,"tab-home"); capture("return","Product detail");
                main.onBackPressed(); capture("back","Canvas bag");
                tap(root,"cover"); capture("covered","Covered products");
                tap(root,"uncover"); capture("uncovered","Canvas bag");
            }
            assertTrue(requests.isEmpty());
        } finally {
            controller.pause().stop().destroy();
        }
    }
}
