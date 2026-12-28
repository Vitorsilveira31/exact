package exact.android;

import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.View.MeasureSpec;
import android.view.ViewGroup.LayoutParams;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

/** A frame with `frame-sizing="content-height"` in the scroller of the canvas. */
final class FrameFitTest {
    private static final int REFRESH = 28;
    private static final String SOURCE = "data:text/html,Hello";
    private final SceneState scene;
    private final SceneNode list;
    private final SceneNode node = new SceneNode(4);
    private final ExactCanvasView canvas;
    private final FrameLayout root;
    private final ExactFrameHost host;
    private final List<Integer> commits;
    private final List<String> reports = new ArrayList<>();

    FrameFitTest(CanvasHandoffTest page) {
        scene = page.scene;
        list = page.list;
        canvas = page.canvas;
        commits = page.commits;
        root = new FrameLayout(page.canvas.getContext());
        root.addView(page.canvas);
        host = new ExactFrameHost(root, scene, page.canvas, (revision, id, generation, kind, value) -> {
            if (kind == 39) reports.add(id + " " + value);
            return Unit.INSTANCE;
        });
        node.setKind(KIND_FRAME);
        node.setParentId(3);
        node.setWidth(21);
        node.setHeight(1);
        node.setBorderLeft(20);
        list.setChildren(new int[]{4});
        scene.getNodes().put(4, node);
    }

    private static void check(boolean ok, String message) {
        if (!ok) throw new AssertionError(message);
    }

    private void show(int flags) {
        var text = SOURCE.getBytes();
        var frame = ByteBuffer.allocate(13 + text.length).order(ByteOrder.LITTLE_ENDIAN);
        frame.putInt(0x46575845).putInt(4).put((byte) flags).putInt(text.length).put(text).flip();
        host.invoke(frame);
        layout();
    }

    private FrameLayout mount() { return (FrameLayout) root.getChildAt(0); }
    private WebView web() { return (WebView) mount().getChildAt(0); }

    private void layout() {
        host.sync();
        var size = (FrameLayout.LayoutParams) mount().getLayoutParams();
        check(size.gravity == (Gravity.LEFT | Gravity.TOP), "a right-to-left window mirrors the frame's place");
        mount().measure(
                MeasureSpec.makeMeasureSpec(size.width, MeasureSpec.EXACTLY),
                MeasureSpec.makeMeasureSpec(size.height, MeasureSpec.EXACTLY));
        mount().layout(0, 0, size.width, size.height);
    }

    private void expect(String message, String... sizes) {
        check(reports.equals(List.of(sizes)), message + " " + reports);
        reports.clear();
    }

    private static String size(String width, String height) { return "4 " + width + "\n" + height + "\n" + SOURCE; }

    private static void load(WebView web, String url) {
        WebViewClient client = web.getWebViewClient();
        web.loadUrl(url);
        client.onPageStarted(web, url, null);
        client.doUpdateVisitedHistory(web, url, false);
        client.onPageFinished(web, url);
    }

    private static void send(View view, long time, int action, int x, int y) {
        var event = MotionEvent.obtain(1, time, action, x, y, 0);
        check(view.dispatchTouchEvent(event), "refused touch " + action);
        event.recycle();
    }

    /** Starts a drag that the canvas takes over, and does not end it. */
    private void startDrag(View view) {
        list.setScrollY(0);
        send(view, 1, ACTION_DOWN, 80, 140);
        send(view, 21, ACTION_MOVE, 80, 60);
        check(list.getScrollY() > 0, "the canvas has the drag");
    }

    /** The canvas follows a new contact beside the frame. */
    private void canvasIsFree(String after) {
        list.setScrollY(0);
        int y = 140;
        for (int action : new int[]{ACTION_DOWN, ACTION_MOVE, ACTION_CANCEL}) {
            var event = MotionEvent.obtain(41, 41 + 10 * action, action, 300, y, 0);
            check(canvas.onTouchEvent(event), after + " refused " + action);
            event.recycle();
            y = 60;
        }
        check(list.getScrollY() > 0, after);
    }

    /** Drags the frame, and returns the actions that its page saw. */
    private List<Integer> drag(int step, int... points) {
        var page = web();
        page.touchesForTest.clear();
        list.setScrollY(0);
        for (int i = 0; i < points.length; i += 2) {
            int action = i == 0 ? ACTION_DOWN : i == points.length - 2 ? ACTION_UP : ACTION_MOVE;
            send(mount(), 1 + (long) step * i / 2, action, points[i], points[i + 1]);
        }
        return page.touchesForTest.stream().map(MotionEvent::getActionMasked).toList();
    }

    private void drags(String name, boolean app, int step, int... points) {
        var seen = drag(step, points);
        check(seen.equals(app ? List.of(ACTION_DOWN, ACTION_CANCEL) : List.of(ACTION_DOWN, ACTION_MOVE, ACTION_UP)),
                name + " page " + seen);
        check(list.getScrollY() > 0 == app, name + " app " + list.getScrollY());
    }

    /** Drags the frame along y and checks whether that refreshed the list once or stayed with the page. */
    private void pulls(String name, boolean refreshes, int from, int to) {
        commits.clear();
        var seen = drag(20, 80, from, 80, to, 80, to);
        check(seen.equals(refreshes ? List.of(ACTION_DOWN, ACTION_CANCEL) : List.of(ACTION_DOWN, ACTION_MOVE, ACTION_UP)),
                name + " page " + seen);
        check(commits.equals(refreshes ? List.of(REFRESH) : List.of()), name + " app " + commits);
        check(list.getScrollY() == 0, name + " moved the rows");
    }

    private void pullsAShortList() {
        int flags = list.getFlags();
        float content = list.getContentHeight();
        list.setContentHeight(150);
        list.setScrollY(0);
        layout();
        pulls("a short list without `refresh`", false, 20, 320);
        list.setFlags(flags | PullRefreshKt.FLAG_REFRESH);
        web().scrolledForTest = web().getMeasuredHeight() - web().getHeight();
        pulls("a page at its end, dragged up", false, 140, 20);
        pulls("a page at its end, dragged down", false, 20, 320);
        web().scrolledForTest = 0;
        pulls("a page at its top", true, 20, 320);
        pulls("before the app has answered", false, 20, 320);
        canvas.releaseSettlement$main(list.getId(), REFRESH).invoke();
        list.setFlags(flags);
        list.setContentHeight(content);
    }

    void run() {
        show(128); // The first inner size matches the 1 px mount.
        node.setWidth(220);
        node.setHeight(150);
        layout();
        var web = web();
        web.documentForTest = 960;
        layout();
        expect("a height before the load");
        load(web, web.getUrl());
        check(mount().layoutForTest, "a loaded page asks for its layout");
        layout();
        layout();
        expect("one report a size", size("220.0", "480.0"));
        check(web.getWidth() == 200 && web.getHeight() == 150 && web.canScrollVertically(1), "capped page");

        node.setHeight(480);
        layout();
        check(web.getHeight() == 480 && !web.canScrollVertically(1), "fitted page");
        node.setWidth(420);
        layout();
        expect("a wider frame", size("420.0", "240.0"));
        // The engine can drop a report while the width changes, so a width that returns reports again.
        node.setWidth(220);
        host.sync();
        node.setWidth(420);
        layout();
        expect("a width that returns", size("420.0", "240.0"));
        web.documentForTest = 400;
        layout();
        expect("a changed document", size("420.0", "100.0"));

        // The error page of a failed link has no height for the frame.
        var next = "https://example.com/next";
        web.documentForTest = 4000;
        web.getWebViewClient().onPageStarted(web, next, null);
        layout();
        expect("a page that has not loaded");
        load(web, next);
        layout();
        expect("a followed link", size("420.0", "1000.0"));

        node.setHeight(1000);
        layout();
        drags("vertical", true, 20, 80, 140, 80, 60, 80, 60);
        drags("within the slop", false, 20, 80, 140, 80, 135, 80, 135);
        drags("after a hold", false, 600, 80, 140, 80, 60, 80, 60);
        drags("horizontal", false, 20, 80, 140, 160, 140, 160, 140);
        list.setContentHeight(700);
        drags("where the app has no more to show", false, 20, 80, 140, 80, 60, 80, 60);
        drags("sideways there", false, 20, 80, 140, 160, 140, 160, 140);
        list.setContentHeight(1000);

        node.setWidth(220);
        web.documentForTest = 2000;
        layout();
        startDrag(mount());
        send(mount(), 31, ACTION_DOWN, 80, 60);
        send(mount(), 32, ACTION_UP, 80, 60);
        canvasIsFree("a second contact without the end of the first");
        node.setHeight(150);
        layout();
        drags("in a capped page", false, 20, 80, 140, 80, 60, 80, 60);
        pullsAShortList();

        // A frame that leaves in the middle of a drag gives the canvas back.
        node.setHeight(1000);
        layout();
        startDrag(root);
        scene.getNodes().remove(4);
        host.sync();
        canvasIsFree("a frame that left, through its parent");
        scene.getNodes().put(4, node);
        show(128);
        startDrag(mount());
        scene.getNodes().remove(4);
        host.sync();
        canvasIsFree("a frame that left");
        scene.getNodes().put(4, node);
        node.setHeight(150);
        reports.clear();

        // Without `frame-sizing` the page fills its frame, reports no size and keeps its drags.
        scene.getNodes().remove(4);
        host.sync();
        scene.getNodes().put(4, node);
        show(0);
        web().documentForTest = 100;
        load(web(), web().getUrl());
        layout();
        check(web().getLayoutParams().height == LayoutParams.MATCH_PARENT, "a page that fills its frame");
        expect("a fixed frame");
        drags("in a fixed frame", false, 20, 80, 140, 80, 60, 80, 60);
    }
}
