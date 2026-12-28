package exact.android;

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

// What becomes of a scroll that a touch, a wheel or the app interrupts, on the production canvas.
// A rail of cards 300 wide is above a list, and a native view and bare page are below them.
final class InterruptedScrollTest {
    private static final int RAIL = 3;
    private static final int LIST = 4;
    private static final int ON_RAIL = 50;
    private static final int ON_LIST = 300;

    private enum Touch {
        NATIVE(550), PAGE(660), RAIL(ON_RAIL), LIST(ON_LIST);

        final int y;

        Touch(int y) { this.y = y; }
    }

    private final CanvasHandoffTest.ScrollContext context = new CanvasHandoffTest.ScrollContext();
    private final SceneState scene = new SceneState();
    private final SceneNode rail = scroller(RAIL, 0, 100, 2 | 16);
    private final SceneNode list = scroller(LIST, 200, 200, 16);
    private final List<String> rests = new ArrayList<>();
    private final ExactCanvasView canvas;
    private long time;

    private InterruptedScrollTest() {
        context.getResources().getDisplayMetrics().density = 1f;
        var page = new SceneNode(1);
        page.setWidth(400);
        page.setHeight(700);
        page.setChildren(new int[]{RAIL, LIST, 5});
        var map = new SceneNode(5);
        map.setKind(KIND_NATIVE_VIEW);
        map.setY(500);
        map.setWidth(300);
        map.setHeight(100);
        for (var node : List.of(page, rail, list, map)) {
            if (node != page) node.setParentId(1);
            scene.getNodes().put(node.getId(), node);
        }
        scene.setRoots(new int[]{1});
        scene.setTrackNativeViews(true);
        rail.setContentWidth(1500);
        list.setContentHeight(1000);
        snapRail(true);
        for (int i = 0; i < 5; i++) card(10 + i, i * 300);
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    if (kind == CanvasTouchMathKt.SCROLL_ENDED) rests.add(id + " at " + value);
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
        VelocityTracker.yForTest.clear();
        canvas.onSceneUpdated();
    }

    private static SceneNode scroller(int id, int y, int height, int flags) {
        var node = new SceneNode(id);
        node.setKind(KIND_SCROLL);
        node.setFlags(FLAG_SCROLLS);
        node.setY(y);
        node.setWidth(300);
        node.setHeight(height);
        node.setContentWidth(300);
        node.setContentHeight(height);
        node.scrollFlags = (byte) flags;
        return node;
    }

    private void snapRail(boolean mandatory) {
        scene.readSnap$main(RAIL, 32, ByteBuffer.allocate(18).put((byte) 1).put((byte) (mandatory ? 1 : 0)).putFloat(0)
                .putFloat(0).putFloat(0).putFloat(0).flip());
    }

    private void card(int id, float x) {
        scene.readSnap$main(id, 64, ByteBuffer.allocate(23).putInt(RAIL).put((byte) 1).put((byte) 0).put((byte) 0)
                .putFloat(x).putFloat(0).putFloat(300).putFloat(100).flip());
    }

    /** The list has a stop every 100 points. */
    private void placeList() {
        scene.readSnap$main(LIST, 32, ByteBuffer.allocate(18).put((byte) 2).put((byte) 1).putFloat(0).putFloat(0)
                .putFloat(0).putFloat(0).flip());
        for (int i = 0; i < 9; i++) {
            scene.readSnap$main(20 + i, 64, ByteBuffer.allocate(23).putInt(LIST).put((byte) 0).put((byte) 1).put((byte) 0)
                    .putFloat(0).putFloat(i * 100).putFloat(300).putFloat(100).flip());
        }
        scene.getPlacements$main().attach(report -> {
            if (report.getCompleted()) rests.add(report.getId() + " at " + report.getOffset());
            return Unit.INSTANCE;
        }, node -> Unit.INSTANCE);
        var mounts = ByteBuffer.allocate(20).putInt(0x504c5845).putInt(1)
                .putInt(LIST).putInt(list.getGeneration()).putInt(0);
        scene.getPlacements$main().read(scene, mounts.flip(), new int[0]);
        scene.getPlacements$main().commit(scene);
    }

    private boolean send(int action, int x, int y) {
        var event = MotionEvent.obtain(1L, time += 20, action, x, y, 0);
        event.setPointerIdForTest(7);
        boolean taken = canvas.onTouchEvent(event);
        event.recycle();
        return taken;
    }

    private void wheel(int y, float up, boolean across) {
        var step = MotionEvent.obtain(1L, time += 20, ACTION_SCROLL, 80, y, across ? android.view.KeyEvent.META_SHIFT_ON : 0);
        step.wheelForTest = up;
        expect(CanvasScrollKt.scrollByWheel(canvas, step, false), "the wheel turns nothing");
    }

    private void frames(boolean halfway) {
        context.halfway = halfway;
        var due = List.copyOf(canvas.framesForTest);
        canvas.framesForTest.clear();
        due.forEach(Runnable::run);
    }

    private void settle() {
        for (int i = 0; i < 4; i++) frames(false);
        expect(canvas.framesForTest.isEmpty(), "still moves");
    }

    private void expect(boolean ok, String message) {
        if (!ok) throw new AssertionError(message + ": rail " + rail.getScrollX() + ", list " + list.getScrollY() + ", ended " + rests);
    }

    private void ended(String... expected) {
        expect(rests.equals(List.of(expected)), "expected " + List.of(expected));
        rests.clear();
    }

    /** Leaves the rail between two cards, on its way to the second one. */
    private void flickRail() {
        send(ACTION_DOWN, 280, ON_RAIL);
        send(ACTION_MOVE, 84, ON_RAIL);
        send(ACTION_UP, 84, ON_RAIL);
        frames(true);
        expect(rail.getScrollX() == 240, "the rail is not on its way");
    }

    private void flingList() {
        flingList(140);
    }

    private void flingList(int to) {
        VelocityTracker.yForTest.put(7, -800f);
        send(ACTION_DOWN, 80, ON_LIST);
        send(ACTION_MOVE, 80, ON_LIST - 56);
        send(ACTION_UP, 80, ON_LIST - 56);
        VelocityTracker.yForTest.clear();
        frames(true);
        expect(list.getScrollY() == to && !canvas.framesForTest.isEmpty(), "the list does not coast");
    }

    private void tap(Touch touch) {
        if (send(ACTION_DOWN, 80, touch.y)) send(ACTION_UP, 80, touch.y);
    }

    static void run() {
        for (var touch : List.of(Touch.NATIVE, Touch.PAGE, Touch.RAIL)) {
            for (boolean wheel : new boolean[]{false, true}) {
                var app = new InterruptedScrollTest();
                if (wheel) app.wheel(ON_LIST, -140, false);
                else app.flingList();
                app.send(ACTION_DOWN, 80, touch.y);
                app.ended("4 at 140.0/800.0");
                app.send(ACTION_UP, 80, touch.y);
                app.settle();
                app.ended();
            }
        }

        // The finger that holds the list keeps its end until it lifts.
        var held = new InterruptedScrollTest();
        held.flingList();
        held.send(ACTION_DOWN, 80, ON_LIST);
        held.ended();
        held.send(ACTION_UP, 80, ON_LIST);
        held.ended("4 at 140.0/800.0");

        for (var touch : Touch.values()) {
            for (boolean wheel : new boolean[]{false, true}) {
                var app = new InterruptedScrollTest();
                if (wheel) app.wheel(ON_RAIL, -240, true);
                else app.flickRail();
                app.tap(touch);
                app.ended();
                app.settle();
                app.expect(app.rail.getScrollX() == 300, "between two cards after " + touch);
                app.ended("3 at 300.0/1200.0");
            }
        }

        // A rail that only prefers its stops can rest anywhere, so it ends where the touch stops it.
        for (var touch : List.of(Touch.NATIVE, Touch.PAGE, Touch.LIST)) {
            var loose = new InterruptedScrollTest();
            loose.snapRail(false);
            loose.send(ACTION_DOWN, 290, ON_RAIL);
            loose.send(ACTION_MOVE, 54, ON_RAIL);
            loose.send(ACTION_UP, 54, ON_RAIL);
            loose.frames(true);
            loose.expect(loose.rail.getScrollX() == 260, "the loose rail is not on its way");
            loose.send(ACTION_DOWN, 80, touch.y);
            loose.ended("3 at 260.0/1200.0");
            loose.send(ACTION_UP, 80, touch.y);
            loose.settle();
            loose.ended();
        }

        // So does a list that moves down and has its stops across.
        for (var touch : List.of(Touch.NATIVE, Touch.PAGE, Touch.RAIL)) {
            var crossed = new InterruptedScrollTest();
            crossed.list.setContentWidth(900);
            crossed.scene.readSnap$main(LIST, 32, ByteBuffer.allocate(18).put((byte) 1).put((byte) 1).putFloat(0)
                    .putFloat(0).putFloat(0).putFloat(0).flip());
            crossed.flingList();
            crossed.send(ACTION_DOWN, 80, touch.y);
            crossed.ended("4 at 140.0/800.0");
            crossed.send(ACTION_UP, 80, touch.y);
            crossed.settle();
            crossed.ended();
            crossed.expect(crossed.list.getScrollX() == 0 && crossed.list.getScrollY() == 140, "the list goes on");
        }

        // A touch that catches the rail before its next frame does not add another step to each frame.
        var caught = new InterruptedScrollTest();
        caught.flickRail();
        caught.tap(Touch.PAGE);
        caught.tap(Touch.RAIL);
        caught.expect(caught.canvas.framesForTest.size() == 1, "steps that wait: " + caught.canvas.framesForTest.size());
        caught.settle();
        caught.ended("3 at 300.0/1200.0");

        // A list that keeps its rows in place reports its own end.
        for (var touch : List.of(Touch.PAGE, Touch.LIST)) {
            var placed = new InterruptedScrollTest();
            placed.placeList();
            placed.flingList(120);
            placed.tap(touch);
            placed.ended();
            placed.settle();
            placed.ended(touch == Touch.PAGE ? "4 at 200.0" : "4 at 100.0");
        }

        // The rail goes on beside a drag, and each scroller tells its own end.
        var beside = new InterruptedScrollTest();
        beside.flickRail();
        beside.send(ACTION_DOWN, 80, ON_LIST);
        beside.send(ACTION_MOVE, 80, ON_LIST - 56);
        beside.frames(true);
        beside.expect(beside.rail.getScrollX() == 270 && beside.list.getScrollY() == 40, "the rail lost its motion");
        beside.send(ACTION_MOVE, 80, ON_LIST - 76);
        beside.settle();
        beside.ended("3 at 300.0/1200.0");
        beside.send(ACTION_UP, 80, ON_LIST - 76);
        beside.ended("4 at 60.0/800.0");

        // A wheel over the list, and a finger that catches the rail again.
        var turned = new InterruptedScrollTest();
        turned.flickRail();
        turned.wheel(ON_LIST, -40, false);
        turned.frames(true);
        turned.send(ACTION_DOWN, 280, ON_RAIL);
        turned.ended("4 at 40.0/800.0");
        turned.settle();
        turned.expect(turned.rail.getScrollX() == 270, "the finger does not hold the rail");
        turned.send(ACTION_MOVE, 84, ON_RAIL);
        turned.send(ACTION_UP, 84, ON_RAIL);
        turned.settle();
        turned.expect(turned.rail.getScrollX() == 600 || turned.rail.getScrollX() == 300, "between two cards");
        turned.expect(turned.rests.size() == 1, "one end");

        // The system takes the finger from the rail, as for its back gesture.
        var cancelled = new InterruptedScrollTest();
        cancelled.send(ACTION_DOWN, 280, ON_RAIL);
        cancelled.send(ACTION_MOVE, 84, ON_RAIL);
        cancelled.send(ACTION_CANCEL, 84, ON_RAIL);
        cancelled.settle();
        cancelled.ended("3 at 300.0/1200.0");

        // Cards that change on the way: the rail ends at a stop of the new ones.
        var resized = new InterruptedScrollTest();
        resized.flickRail();
        resized.tap(Touch.PAGE);
        for (int i = 0; i < 5; i++) resized.card(10 + i, i * 280);
        resized.canvas.onSceneUpdated();
        resized.settle();
        resized.ended("3 at 280.0/1200.0");

        // An offset that the app writes on the way wins.
        var written = new InterruptedScrollTest();
        written.flickRail();
        written.tap(Touch.PAGE);
        written.scene.setRevision(written.scene.getRevision() + 1);
        var write = SceneMetadataKt.readScrollRequest(written.scene, written.rail, 4, ByteBuffer.allocate(4).putFloat(900).flip());
        SceneMetadataKt.applyScrollBounds(written.rail, null, write, false);
        written.canvas.applyAuthoredScroll$main();
        written.canvas.onSceneUpdated();
        written.settle();
        written.ended("3 at 900.0/1200.0");

        // A touch elsewhere closes a row of swipe actions, also while the row glides to a stop.
        for (var touch : List.of(Touch.NATIVE, Touch.PAGE)) {
            var swiped = new InterruptedScrollTest();
            swiped.rail.setFlags(FLAG_SCROLLS | FLAG_SWIPE_ROW);
            swiped.flickRail();
            swiped.tap(touch);
            swiped.settle();
            swiped.ended("3 at 0.0/1200.0");
        }

        // A page that is covered on the way holds a rail at rest when it returns.
        var covered = new InterruptedScrollTest();
        covered.flickRail();
        covered.tap(Touch.PAGE);
        covered.scene.getNodes().get(1).setFlags(FLAG_COVERED);
        covered.canvas.onSceneUpdated();
        covered.settle();
        covered.expect(covered.rail.getScrollX() == 300, "the covered rail is between two cards");
        covered.ended("3 at 300.0/1200.0");
        VelocityTracker.yForTest.clear();
        System.out.println("InterruptedScrollTest passed");
    }
}
