package dev.exact.c23;

import android.app.Dialog;
import android.content.Intent;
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
    private java.io.File output = OUT;

    private void visit(StringBuilder data, View view, int x, int y) {
        // Match RustRender's visible labels and IDs, including ancestor opacity.
        if (view.getVisibility() != View.VISIBLE || view.getAlpha() <= 0f) return;
        x += view.getLeft(); y += view.getTop();
        String text = view instanceof TextView ? ((TextView)view).getText().toString() : "";
        String id = Main.testId(view);
        data.append(id).append('\t').append(text).append('\t').append(x).append('\t').append(y)
            .append('\t').append(view.getWidth()).append('\t').append(view.getHeight()).append('\n');
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup)view;
            for (int i=0;i<group.getChildCount();i++) visit(data,group.getChildAt(i),x,y);
        }
    }

    private void capture(String phase, String label) throws Exception {
        if ("apple-gestures".equals(APP)) settleGestures();
        page.dispatchApplyWindowInsets(new WindowInsets.Builder().build());
        layout(page);
        assertEquals(0,page.getPaddingLeft()+page.getPaddingTop()+page.getPaddingRight()+page.getPaddingBottom());
        ModernFixture.displayed(root,label);
        StringBuilder data = new StringBuilder();
        visit(data,root,0,0);
        draw(page,phase,data.toString(),null,output);
    }

    private void afterClose(Dialog dialog, String phase, String state, int cancels) throws Exception {
        assertFalse(dialog.isShowing());
        assertTrue(Native.dialog() < 0);
        assertEquals(state, label(root, "state"));
        assertEquals("cancels:" + cancels, label(root, "cancels"));
        capture(phase, state);
    }

    private void confirm(String action, String phase, String state, boolean modified) throws Exception {
        Dialog alert = open(root, "open");
        View content = alert.getWindow().getDecorView();
        ModernFixture.displayed(content, "This cannot be undone.");
        assertEquals(modified ? "Another action" : "Keep", label(content, "keep"));
        assertEquals(!modified, content.findViewWithTag("remove").isEnabled());
        assertTrue(content.findViewWithTag(action).isEnabled());
        tap(content, action);
        afterClose(alert, phase, state, 0);
    }

    private void activate(String title, String phase, String expected) throws Exception {
        assertTrue(ModernFixture.displayed(root, title).performClick());
        capture(phase, expected);
    }

    private void scrollSection(String phase) throws Exception {
        View view = ModernFixture.displayed(root, "Peaks");
        while (!(view instanceof Surfaces.Sections)) view = (View)view.getParent();
        view.scrollTo(0,104);
        assertEquals(104,view.getScrollY());
        capture(phase,"Peak");
        view.scrollTo(0,0);
    }

    @Test public void render() throws Exception {
        renderIdentity(null);
    }

    public void renderIdentity(java.util.function.Function<android.app.Activity,String> identity) throws Exception {
        var controller = Robolectric.buildActivity(Main.class);
        BlockingQueue<Reply> requests = new LinkedBlockingQueue<>();
        Main main = controller.get();
        var reads = new java.util.concurrent.Semaphore(0);
        if ("frame".equals(APP) || "stocktake".equals(APP)) FrameExercise.prepare();
        if (identity != null) {
            assertEquals("process-identity", APP);
            output = new java.io.File(OUT.getParentFile(), "c23");
            // setup() can run the main looper before returning. Publish each
            // module response only after its pending frame has been drawn.
            main.processIdentity = () -> {
                try {
                    assertTrue(reads.tryAcquire(25, java.util.concurrent.TimeUnit.SECONDS));
                } catch (InterruptedException e) {
                    Thread.currentThread().interrupt();
                    return null;
                }
                return org.json.JSONObject.quote(identity.apply(main)).getBytes(java.nio.charset.StandardCharsets.UTF_8);
            };
        }
        main.connections = url -> new Reply(url,requests);
        main.sockets = () -> { throw new AssertionError("unexpected socket"); };
        if ("sentry".equals(APP)) main.sockets = () -> { throw new java.io.IOException("offline"); };
        StudioFixture studio = new StudioFixture();
        if ("studio".equals(APP)) main.sockets = studio;
        ImagesFixture photos = "apple-images".equals(APP) ? new ImagesFixture() : null;
        if (photos != null) main.sockets = photos;
        controller.setup();
        try {
            ViewGroup content = main.findViewById(android.R.id.content);
            page = (ScrollView)content.getChildAt(0);
            root = page.getChildAt(0);
            if ("frame".equals(APP)) {
                FrameExercise.exercise(main, root, this::capture);
            } else if ("stocktake".equals(APP)) {
                StockRun.exercise(main, root, this::capture);
            } else if ("sentry".equals(APP)) {
                capture("initial", "Send test error");
                assertTrue(root.findViewWithTag("send").isEnabled());
                assertTrue(root.findViewWithTag("message").isEnabled());
                assertNull(root.findViewWithTag("event-id"));
            } else if ("process-identity".equals(APP)) {
                assertNotNull(identity);
                String id = identity.apply(main);
                for (int i = 0; i < 2; i++) {
                    if (i > 0) tap(root,"refresh");
                    assertTrue(Native.requestToken(0) > 0);
                    assertNull(root.findViewWithTag("identity"));
                    capture(i == 0 ? "initial" : "refreshing", "Read again");
                    reads.release();
                    LoopbackFixture.await(() -> Native.requestToken(0) == 0);
                    assertEquals(id, label(root, "identity"));
                    capture(i == 0 ? "loaded" : "refreshed", id);
                }
            } else if ("hello".equals(APP)) {
                capture("initial","Hello world");
            } else if ("koma".equals(APP)) {
                var result = new java.util.concurrent.atomic.AtomicReference<java.util.function.Consumer<Boolean>>();
                main.koma.copy = (window, rect, callback) -> {
                    assertSame(main.getWindow(), window);
                    assertEquals(WIDTH, rect.width());
                    assertEquals(HEIGHT, rect.height());
                    assertNull(result.getAndSet(callback));
                };
                controller.windowFocusChanged(true);
                layout(content);
                capture("initial", "Press Control+Shift+PrintScreen to capture once.");
                assertNull(result.get());
                assertTrue(ModernFixture.displayed(root, "Capture all displays").performClick());
                capture("pending", "Capturing");
                result.get().accept(true);
                capture("done", "App window: 402 × 920 px, 160 DPI.");
            } else if ("files".equals(APP)) {
                FilesRun.exercise(main, root, this::capture);
            } else if ("sdui-demo".equals(APP)) {
                layout(page);
                ModernFixture.displayed(root, "Exact SDUI Showcase");
                tap(root, "nav-artifacts");
                capture("preview", "Sandbox closed (0 live WebViews).");
            } else if (photos != null) {
                photos.exercise(root, requests, phase -> capture(phase, "Remote image: error"));
            } else if ("apple-navigation".equals(APP)) {
                capture("initial", "0");
                tap(root, "external");
                Intent link = org.robolectric.Shadows.shadowOf(main).getNextStartedActivity();
                assertNotNull(link);
                assertEquals(Intent.ACTION_VIEW, link.getAction());
                assertEquals("https://example.com", link.getDataString());
                assertFalse(main.isFinishing());
                tap(root, "chrome"); capture("transparent", "Change chrome");
                tap(root, "chrome"); capture("hidden", "Change chrome");
                tap(root, "reset"); capture("reset", "Home");
                tap(root, "detail"); capture("detail", "1 move");
                main.onBackPressed(); capture("back", "1");
                tap(root, "detail"); capture("second", "2 moves");
                main.onBackPressed(); capture("returned", "2");
            } else if ("product-tabs".equals(APP)) {
                capture("initial", "A waxed canvas tote.");
                assertTrue(ModernFixture.displayed(root, "Details").isSelected());
                activate("Reviews", "reviews", "4.8 from 210 reviews.");
                activate("Stock", "stock", "12 in stock.");
                assertTrue(ModernFixture.displayed(root, "Stock").isSelected());
                assertFalse(ModernFixture.displayed(root, "Reviews").isSelected());
                activate("Open", "filtered", "Open");
                assertTrue(((android.widget.CompoundButton)ModernFixture.displayed(root, "Open")).isChecked());
                activate("Sort by price", "sorted", "Sort by price");
                assertTrue(ModernFixture.displayed(root, "Sort by price").isSelected());
                activate("Reload", "reloaded", "Reload");
                activate("Upload more", "uploaded", "Upload more");
                activate("Hide promo", "hidden", "Free shipping this week");
                activate("Delete item", "confirm", "This cannot be undone.");
                activate("Cancel", "cancelled", "12 in stock.");
                activate("Delete item", "reopened", "Delete");
                activate("Delete", "dismissed", "12 in stock.");
            } else if ("apple-text".equals(APP)) {
                capture("initial", "Product details");
            } else if ("forma-starter".equals(APP)) {
                capture("initial", "0 actions");
                tap(root, "starter-primary"); capture("primary", "1 action");
                tap(root, "starter-secondary"); capture("secondary", "2 actions");
                tap(root, "starter-tertiary"); capture("tertiary", "3 actions");
                tap(root, "starter-icon"); capture("icon", "4 actions");
            } else if ("apple-appearance".equals(APP)) {
                capture("initial", "0");
                scrollSection("sticky");
                assertEquals(0f, root.findViewWithTag("faded").getAlpha(), 0f);
                assertFalse(root.findViewWithTag("inherited-none").isClickable());
                assertFalse(root.findViewWithTag("styled-disabled").isEnabled());
                tap(root, "transparent-hit"); capture("transparent-hit", "1");
                tap(root, "restored"); capture("restored", "2");
                tap(root, "toggle-disabled"); capture("enabled", "2");
                assertTrue(root.findViewWithTag("styled-disabled").isEnabled());
                tap(root, "styled-disabled"); capture("styled", "3");
                tap(root, "advance"); capture("half", "3");
                assertEquals(.5f, root.findViewWithTag("faded").getAlpha(), 0f);
                scrollSection("static");
                tap(root, "advance"); capture("opaque", "3");
                assertEquals(1f, root.findViewWithTag("faded").getAlpha(), 0f);
                tap(root, "toggle-disabled"); capture("disabled", "3");
                assertFalse(root.findViewWithTag("styled-disabled").isEnabled());
            } else if ("apple-vectors".equals(APP)) {
                capture("initial", "Ready");
                tap(root, "icon-button"); capture("pressed", "Pressed");
                tap(root, "disable");
                assertFalse(root.findViewWithTag("disabled-button").isEnabled());
                capture("disabled", "Pressed");
                tap(root, "disable");
                assertTrue(root.findViewWithTag("disabled-button").isEnabled());
                capture("enabled", "Pressed");
                tap(root, "disabled-button"); capture("ready", "Ready");
                tap(root, "unrelated"); capture("bumped", "1");
            } else if ("apple-gestures".equals(APP)) {
                prepareGestures();
                capture("initial", "Exact Gestures");
                swipeFirstRow(root);
                capture("deleted", "Swipes: 0 (none) · Rows: 2 · Holds: 0 · Drops: 0");
                swipeFirstRow(root);
                capture("single", "Swipes: 0 (none) · Rows: 1 · Holds: 0 · Drops: 0");
                swipeFirstRow(root);
                capture("empty", "Swipes: 0 (none) · Rows: 0 · Holds: 0 · Drops: 0");
                tap(root, "toggle-drawer"); capture("open", "Drawer: 124px");
                tap(root, "toggle-drawer"); capture("closed", "Drawer: 64px");
                swipe(root, 80, 138, 175);
                capture("right", "Swipes: 1 (right)");
                swipe(root, 365, 138, -285);
                capture("left", "Swipes: 2 (left)");
                swipe(root, 90, 138, 110);
                capture("rest", "Swipes: 2 (left)");
                swipe(root, 80, 138, 175);
                capture("reversed", "Swipes: 3 (right)");
                tap(root, "tab-reorder");
                capture("reorder", "Drops: 0 · none");
                assertNull(root.findViewWithTag("swipe-card"));
                reorder(root, this::capture);
                tap(root, "reset-reorder"); capture("reset", "Drops: 0 · none");
                tap(root, "tab-gestures"); capture("remounted", "Swipes: 3 (right)");
                gesturesAfterRemount(root, this::capture);
                tap(root, "close-sheet"); capture("sheet-closed", "Detent: 0px");
            } else if ("apple-fields".equals(APP)) {
                capture("initial","Next");
                tap(root,"advance"); capture("full-name","Next");
                tap(root,"advance"); capture("empty","Next");
            } else if ("apple-list".equals(APP)) {
                Reply req = next(requests,"list.example");
                assertEquals("/rows/1",req.getURL().getPath());
                assertEquals("GET",req.getRequestMethod());
                var data = java.nio.file.Path.of(System.getProperty("listData"));
                android.widget.EditText search = root.findViewWithTag("search");
                assertNotNull(search);
                capture("initial","0|2|false|0");
                search.setText("blue");
                capture("search","blue");
                assertEquals(300,Native.timerDelay(0));
                org.robolectric.shadows.ShadowLooper.idleMainLooper(299, java.util.concurrent.TimeUnit.MILLISECONDS);
                assertTrue(requests.isEmpty());
                org.robolectric.shadows.ShadowLooper.idleMainLooper(1, java.util.concurrent.TimeUnit.MILLISECONDS);
                Reply find = next(requests,"list.example");
                assertEquals("/search/blue",find.getURL().getPath());
                assertEquals("GET",find.getRequestMethod());
                find.reply(200,java.nio.file.Files.readString(data.resolve("search.json")));
                search.setText("later");
                capture("changed","later");
                tap(root,"close-search");
                assertNull(root.findViewWithTag("search"));
                assertTrue(Native.timerDelay(0) < 0);
                capture("closed","0|2|false|0");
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
                var board = studio.pending("GET /board");
                capture("initial","Exact Studio");
                board.reply(200,BOARD);
                awaitTag(root,"select-notes");
                capture("board","Select");
                tap(root,"select-notes");
                var select = studio.pending("POST /select/notes");
                select.reply(409,"{}");
                awaitTag(root,"refused-message");
                capture("refused","select: HTTP 409 from http://127.0.0.1:4740");
                var refresh = studio.pending("GET /board");
                refresh.reply(200,BOARD.replace("\"live\":false","\"live\":true"));
                awaitTag(root,"deselect-notes");
                capture("updated","Deselect");
                tap(root,"deselect-notes");
                studio.pending("POST /deselect/notes").reply(200,ACCEPTED);
                studio.pending("GET /board").reply(200,BOARD);
                awaitTag(root,"select-notes");
                assertNull(root.findViewWithTag("refused-message"));
                capture("deselected","Select");
                android.widget.EditText colour = root.findViewWithTag("colour");
                colour.setText("#ff6600");
                capture("edited","#ff6600");
                tap(root,"edit");
                studio.pending("POST /edit").reply(200,LOCKED);
                studio.pending("GET /board").reply(200,BOARD);
                LoopbackFixture.await(() -> Native.requestToken(0) == 0);
                capture("locked","Choose another token");
                tap(root,"edit");
                studio.pending("POST /edit").reply(200,ACCEPTED);
                studio.pending("GET /board").reply(200,BOARD);
                LoopbackFixture.await(() -> Native.requestToken(0) == 0);
                assertNull(root.findViewWithTag("edit-refused-message"));
                capture("accepted","#ff6600");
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
                tap(root,"row-2");
                var second = file.resolveSibling("note-2.json");
                NotesFixture.read(requests,"/notes/2").reply(200,java.nio.file.Files.readString(second));
                LoopbackFixture.await(() -> "Ideas".equals(label(root,"title")));
                capture("second-detail","Ideas");
                android.widget.EditText title = root.findViewWithTag("title");
                title.setText("Ideas, sorted");
                capture("edited-detail","Ideas, sorted");
                tap(root,"save");
                NotesFixture.save(requests,"2","Ideas, sorted").reply(500,"{}");
                awaitTag(root,"error");
                NotesFixture.read(requests,"/notes").reply(200,java.nio.file.Files.readString(file.resolveSibling("notes.json")));
                LoopbackFixture.await(() -> Native.requestToken(0) == 0);
                capture("failed-save-detail","The note couldn't be saved.");
                tap(root,"save");
                NotesFixture.save(requests,"2","Ideas, sorted").reply(200,
                        java.nio.file.Files.readString(file.resolveSibling("note-2-saved.json")));
                LoopbackFixture.await(() -> Native.requestToken(2) == 0);
                NotesFixture.read(requests,"/notes").reply(200,
                        java.nio.file.Files.readString(file.resolveSibling("notes-saved.json")));
                LoopbackFixture.await(() -> Native.requestToken(0) == 0 && Native.requestToken(2) == 0);
                assertNull(root.findViewWithTag("error"));
                capture("saved-detail","Ideas, sorted");
                main.onBackPressed(); capture("updated","Ideas, sorted");
                tap(root,"row-1");
                req = NotesFixture.read(requests,"/notes/1");
                capture("leaving-detail","Save");
                main.onBackPressed();
                assertEquals(0,Native.requestToken(1));
                req.reply(200,java.nio.file.Files.readString(file));
                frames(2);
                capture("cancelled","Ideas, sorted");
            } else if ("apple-alerts".equals(APP)) {
                capture("initial","Open alert");
                assertEquals("none|0",label(root,"state"));
                assertEquals("cancels:0",label(root,"cancels"));
                assertTrue(Native.dialog() < 0);
                confirm("keep", "kept", "keep|1", false);
                confirm("remove", "removed", "remove|2", false);
                tap(root, "widen");
                assertTrue(ModernFixture.displayed(root, "Disable action").performClick());
                confirm("cancel", "cancelled", "remove|3", true);

                Dialog guard = open(root, "open-guarded");
                guard.cancel();
                assertTrue(guard.isShowing());
                assertEquals("cancels:1", label(root, "cancels"));
                assertEquals("remove|3", label(root, "state"));
                assertTrue(ModernFixture.displayed(guard.getWindow().getDecorView(), "Done guarded").performClick());
                afterClose(guard, "guarded-closed", "remove|4", 1);

                Dialog sheet = open(root, "open-sheet");
                View sheetView = sheet.getWindow().getDecorView();
                Orientation.Panel panel = sheetView.findViewWithTag("sheet");
                assertEquals(240, panel.overlay.getLayoutParams().height);
                assertTrue(ModernFixture.displayed(sheetView, "Resize").performClick());
                assertEquals(288, panel.overlay.getLayoutParams().height);
                tap(sheetView, "close-sheet");
                afterClose(sheet, "sheet-closed", "remove|5", 1);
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
