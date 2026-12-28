package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.view.MotionEvent;
import android.view.View;
import exact.android.images.ImageStore;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

// Two fingers on a scroller of 200 by 300 at (40, 100), on the production canvas at density 2.
// The arena measures from the scroller's centre, which is (140, 250) in the page.
final class PinchTest {
    private static final int GRID = 2;

    private final List<String> heard = new ArrayList<>();
    private final SceneState scene = new SceneState();
    private final SceneNode grid = new SceneNode(GRID);
    private final ExactCanvasView canvas;
    private long time;

    private PinchTest() {
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 2f;
        var page = new SceneNode(1);
        page.setWidth(400);
        page.setHeight(600);
        page.setChildren(new int[]{GRID});
        grid.setParentId(1);
        grid.setKind(KIND_SCROLL);
        grid.setFlags(FLAG_SCROLLS);
        grid.setX(40);
        grid.setY(100);
        grid.setWidth(200);
        grid.setHeight(300);
        grid.setContentWidth(200);
        grid.setContentHeight(900);
        grid.setGestureSpec("pinch(min-delta=0.05)");
        for (var node : List.of(page, grid)) scene.getNodes().put(node.getId(), node);
        scene.setRoots(new int[]{1});
        scene.getScrollableIds().add(GRID);
        scene.getGestureNodeIds().add(GRID);
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(2, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    if (id == GRID && (kind == 77 || kind == 78)) heard.add(kind + " " + value);
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(800, 1200);
        canvas.onSceneUpdated();
        Native.commits.clear();
    }

    private void send(int action, float y, float... second) {
        var event = MotionEvent.obtain(1L, time += 16, action, 200, y, 0);
        event.setPointerIdForTest(0);
        if (second.length > 0) event.setSecondForTest(1, second[0], second[1]);
        canvas.onTouchEvent(event);
        event.recycle();
    }

    /** What the arena reports in answer to the next sample. */
    private static void reports(int kind, String value) {
        Native.commits.add(new String[]{"" + GRID, "" + kind, value});
    }

    private void expect(String... values) {
        if (!heard.equals(List.of(values))) throw new AssertionError("expected " + List.of(values) + ", got " + heard);
        heard.clear();
    }

    private void spread() {
        send(ACTION_DOWN, 400);
        send(ACTION_POINTER_DOWN | 1 << 8, 400, 400, 400);
        int before = Native.takes;
        reports(77, "1.5,-10.0,20.0");
        send(ACTION_MOVE, 440, 400, 340);
        if (Native.takes != before + 1) throw new AssertionError("a frame took " + (Native.takes - before) + " reports");
    }

    static void run() {
        var test = new PinchTest();
        test.spread();
        test.expect("77 1.5,130.0,270.0");
        if (test.grid.getScrollY() != 0) throw new AssertionError("two fingers scrolled");
        reports(78, "1.5,-10.0,20.0");
        test.send(ACTION_POINTER_UP | 1 << 8, 440, 400, 340);
        test.expect("78 1.5,130.0,270.0");
        test.send(ACTION_UP, 440);

        // The canvas of a dialog starts at (30, 60) of the page's window.
        test = new PinchTest();
        var page = new View(new Context());
        page.setScreenLocForTest(10, 20);
        test.canvas.setScreenLocForTest(70, 140);
        test.canvas.setPressViewport$main(page);
        test.spread();
        test.expect("77 1.5,160.0,330.0");

        // Another gesture ends the contact, and the pinch with it.
        reports(78, "1.0,-10.0,20.0");
        test.grid.setGestureSpec("pinch(min-delta=0.2)");
        test.scene.setGesturesVersion(test.scene.getGesturesVersion() + 1);
        test.canvas.onSceneUpdated();
        test.expect("78 1.0,160.0,330.0");

        test = new PinchTest();
        test.send(ACTION_DOWN, 400);
        test.send(ACTION_MOVE, 360);
        test.send(ACTION_MOVE, 260);
        if (test.grid.getScrollY() <= 0) throw new AssertionError("one finger did not scroll");
        // A second finger ends that scroll and can pinch.
        test.send(ACTION_POINTER_DOWN | 1 << 8, 260, 400, 400);
        float stopped = test.grid.getScrollY();
        reports(77, "0.5,-10.0,20.0");
        test.send(ACTION_MOVE, 200, 400, 340);
        test.expect("77 0.5,130.0,270.0");
        if (test.grid.getScrollY() != stopped) throw new AssertionError("the pinch scrolled");
        System.out.println("PinchTest passed");
    }
}
