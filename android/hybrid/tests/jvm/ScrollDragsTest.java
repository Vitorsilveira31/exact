package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.view.MotionEvent;
import android.view.VelocityTracker;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

// What a scroller of 700 px hears of a finger, in order, on the production canvas at density 2.
final class ScrollDragsTest {
    private static final byte ENDS = 16;

    private final List<String> heard = new ArrayList<>();
    private final SceneNode list = new SceneNode(3);
    private final SceneState scene = new SceneState();
    private final ExactCanvasView canvas;
    private long time;

    private ScrollDragsTest(int flags) {
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 2f;
        var page = new SceneNode(1);
        page.setWidth(200);
        page.setHeight(350);
        page.setChildren(new int[]{3});
        list.setParentId(1);
        list.setKind(KIND_SCROLL);
        list.setFlags(FLAG_SCROLLS | flags);
        list.setWidth(200);
        list.setHeight(350);
        list.setContentHeight(2000);
        list.scrollFlags = ENDS;
        for (var node : List.of(page, list)) scene.getNodes().put(node.getId(), node);
        scene.setRoots(new int[]{1});
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(2, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    heard.add(switch (kind) {
                        case 40 -> "start";
                        case 65 -> "end " + value;
                        case CanvasTouchMathKt.SCROLL_ENDED -> "rest";
                        default -> throw new AssertionError("kind " + kind);
                    });
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
        VelocityTracker.yForTest.clear();
    }

    private void send(int action, int x, int y) {
        var event = MotionEvent.obtain(1L, time += 20, action, x, y, 0);
        event.setPointerIdForTest(7);
        if (!canvas.onTouchEvent(event)) throw new AssertionError("unhandled contact " + action);
        event.recycle();
    }

    // The first 16 px clear the touch slop.
    private void drag(int by) {
        send(ACTION_DOWN, 80, 400);
        send(ACTION_MOVE, 80, 400 - (by < 0 ? -16 : 16) - by);
    }

    private void lift(int y, float velocity) {
        VelocityTracker.yForTest.put(7, velocity);
        send(ACTION_UP, 80, y);
    }

    private void frame() {
        var frame = canvas.frameForTest;
        canvas.frameForTest = null;
        frame.run();
    }

    private void expect(String... expected) {
        if (!heard.equals(List.of(expected))) throw new AssertionError("heard " + heard + ", not " + List.of(expected));
    }

    private void place() {
        scene.getPlacements$main().attach(report -> {
            if (report.getCompleted()) heard.add("rest");
            return Unit.INSTANCE;
        }, node -> Unit.INSTANCE);
        shiftRows(0);
    }

    // Core has moved the rows under the finger by this much. The canvas has not applied it yet.
    private void shiftRows(float shift) {
        var mounts = ByteBuffer.allocate(36).putInt(0x504c5845).putInt(1)
                .putInt(3).putInt(list.getGeneration()).putInt(shift != 0 ? 7 : 0);
        if (shift != 0) mounts.putInt(1).putInt(1).putInt(11).putFloat(shift);
        scene.getPlacements$main().read(scene, mounts.flip(), new int[0]);
        scene.getPlacements$main().commit(scene);
    }

    // The one stop is at 100 points.
    private void snap() {
        scene.readSnap$main(3, 32, ByteBuffer.allocate(18).put((byte) 2).put((byte) 1)
                .putFloat(0).putFloat(0).putFloat(0).putFloat(0).flip());
        scene.readSnap$main(4, 64, ByteBuffer.allocate(23).putInt(3).put((byte) 0).put((byte) 1).put((byte) 0)
                .putFloat(0).putFloat(100).putFloat(40).putFloat(40).flip());
    }

    private static ScrollDragsTest listening() {
        return new ScrollDragsTest(FLAG_SCROLL_DRAGS);
    }

    static void run() {
        var held = listening();
        held.send(ACTION_DOWN, 80, 400);
        held.send(ACTION_MOVE, 80, 395);
        held.expect();
        held.send(ACTION_MOVE, 80, 344);
        held.send(ACTION_MOVE, 80, 344);
        held.expect("start");
        held.lift(344, 0);
        held.expect("start", "end 0,0.0,0.0,20.0,0", "rest");

        for (boolean placed : List.of(false, true)) {
            var thrown = listening();
            if (placed) thrown.place();
            thrown.drag(40);
            thrown.lift(344, -800);
            // The stub's fling covers a quarter of the velocity: 200 px, or 100 points past 20.
            thrown.expect("start", "end 0,0.4,0.0,120.0,1");
            thrown.frame();
            thrown.expect("start", "end 0,0.4,0.0,120.0,1", "rest");

            var cancelled = listening();
            if (placed) cancelled.place();
            cancelled.drag(40);
            cancelled.send(ACTION_CANCEL, 80, 344);
            cancelled.expect("start", "end 0,0.0,0.0,20.0,0", "rest");

            // The finger reaches the first row and throws the list past it.
            var top = listening();
            top.list.setScrollY(20);
            if (placed) top.place();
            top.drag(-40);
            top.lift(456, 800);
            top.expect("start", "end 0,-0.4,0.0,0.0,0", "rest");
            if (top.canvas.frameForTest != null) top.frame();
            top.expect("start", "end 0,-0.4,0.0,0.0,0", "rest");
        }

        // Rows above the finger left, and the list now ends above it. The fling goes 300 points back.
        var shrunk = listening();
        shrunk.list.setScrollY(1000);
        shrunk.place();
        shrunk.drag(40);
        shrunk.list.setContentHeight(900);
        shrunk.shiftRows(-300);
        shrunk.lift(344, 2400);
        shrunk.expect("start", "end 0,-1.2,0.0,420.0,1");

        var snapped = listening();
        snapped.snap();
        snapped.drag(40);
        snapped.lift(344, 0);
        snapped.expect("start", "end 0,0.0,0.0,100.0,1");
        snapped.frame();
        snapped.expect("start", "end 0,0.0,0.0,100.0,1", "rest");

        var wheel = listening();
        var step = MotionEvent.obtain(1L, 20, ACTION_SCROLL, 80, 300, 0);
        step.wheelForTest = -1;
        if (!CanvasScrollKt.scrollByWheel(wheel.canvas, step, false)) throw new AssertionError("wheel step");
        if (wheel.list.getScrollY() == 0) throw new AssertionError("the wheel moved nothing");
        wheel.canvas.getWheelEnd$main().run();
        wheel.expect("rest");

        var caught = listening();
        caught.drag(40);
        caught.lift(344, -800);
        caught.heard.clear();
        caught.drag(40);
        caught.lift(344, 0);
        // The stub's stopped fling takes its last offset.
        caught.expect("start", "end 0,0.0,0.0,40.0,0", "rest");

        var edge = listening();
        edge.drag(-40);
        edge.lift(456, 800);
        edge.expect("start", "end 0,-0.4,0.0,0.0,0");

        var across = listening();
        across.list.setContentHeight(350);
        across.list.setContentWidth(900);
        across.list.scrollFlags = ENDS | 2;
        across.send(ACTION_DOWN, 300, 80);
        across.send(ACTION_MOVE, 244, 80);
        across.send(ACTION_UP, 244, 80);
        across.expect("start", "end 0.0,0,20.0,0.0,0", "rest");

        var left = listening();
        left.drag(40);
        left.canvas.detachForTest();
        left.expect("start", "end 0,0.0,0.0,20.0,0", "rest");

        var gone = listening();
        gone.drag(40);
        gone.scene.getNodes().remove(3);
        gone.canvas.onSceneUpdated();
        gone.lift(344, 0);
        gone.expect("start");

        var plain = new ScrollDragsTest(0);
        plain.drag(40);
        plain.lift(344, 0);
        plain.expect("rest");
        VelocityTracker.yForTest.clear();
        System.out.println("ScrollDragsTest passed");
    }
}
