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

// Which card a shelf comes to rest on, and when it says so, on the production canvas at density 2.
// The shelf is 240 points wide. Its cards are 144 wide, 12 apart and centred: B rests at 108, C at 264.
final class SnapChangesTest {
    private static final int SHELF = 3;
    private static final int PAGE = 1;

    private final List<String> heard = new ArrayList<>();
    private final SceneNode shelf = new SceneNode(SHELF);
    private final SceneState scene = new SceneState();
    private final boolean across;
    private final ExactCanvasView canvas;
    private long time;

    private SnapChangesTest(boolean across, String cards) {
        this.across = across;
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 2f;
        var page = new SceneNode(PAGE);
        page.setWidth(240);
        page.setHeight(240);
        page.setChildren(new int[]{SHELF});
        shelf.setParentId(PAGE);
        shelf.setKind(KIND_SCROLL);
        shelf.setFlags(FLAG_SCROLLS);
        shelf.setWidth(240);
        shelf.setHeight(240);
        shelf.scrollFlags = (byte) (16 | (across ? 2 : 0));
        for (var node : List.of(page, shelf)) scene.getNodes().put(node.getId(), node);
        scene.setRoots(new int[]{PAGE});
        port(true, 0);
        cards(cards);
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(2, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    heard.add(switch (kind) {
                        case 67 -> name(value);
                        case CanvasTouchMathKt.SCROLL_ENDED -> "rest";
                        default -> throw new AssertionError("kind " + kind);
                    });
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(480, 480);
        VelocityTracker.yForTest.clear();
        canvas.onSceneUpdated();
    }

    private String name(String value) {
        var parts = value.split(",");
        int at = across ? 2 : 0;
        if (!parts[2 - at].equals("0")) throw new AssertionError("the other axis: " + value);
        int id = Integer.parseInt(parts[at]);
        if (id == 0) return "none";
        if (scene.getNodes().get(id).getGeneration() != Integer.parseInt(parts[at + 1])) throw new AssertionError(value);
        return Character.toString((char) id);
    }

    private void port(boolean mandatory, float leading) {
        scene.readSnap$main(SHELF, 32, ByteBuffer.allocate(18).put((byte) (across ? 1 : 2)).put((byte) (mandatory ? 1 : 0))
                .putFloat(across ? 0 : leading).putFloat(0).putFloat(0).putFloat(across ? leading : 0).flip());
    }

    // One card for each letter, whose code is its node.
    private void cards(String names) {
        cards(names, 144, 3);
    }

    private void cards(String names, float extent, int align) {
        for (int id = 'A'; id <= 'Z'; id++) {
            scene.removeSnap$main(id);
            if (names.indexOf(id) < 0) scene.getNodes().remove(id);
        }
        for (int i = 0; i < names.length(); i++) {
            int id = names.charAt(i);
            scene.getNodes().computeIfAbsent(id, SceneNode::new).setParentId(SHELF);
            float at = i * (extent + 12);
            scene.readSnap$main(id, 64, ByteBuffer.allocate(23).putInt(SHELF)
                    .put((byte) (across ? align : 0)).put((byte) (across ? 0 : align)).put((byte) 0)
                    .putFloat(across ? at : 0).putFloat(across ? 0 : at).putFloat(extent).putFloat(extent).flip());
        }
        float content = names.length() * (extent + 12) - 12;
        shelf.setContentWidth(across ? content : 240);
        shelf.setContentHeight(across ? 240 : content);
    }

    private void place() {
        scene.getPlacements$main().attach(report -> {
            if (report.getCompleted()) heard.add("rest");
            return Unit.INSTANCE;
        }, node -> Unit.INSTANCE);
        var mounts = ByteBuffer.allocate(20).putInt(0x504c5845).putInt(1)
                .putInt(SHELF).putInt(shelf.getGeneration()).putInt(0);
        scene.getPlacements$main().read(scene, mounts.flip(), new int[0]);
        scene.getPlacements$main().commit(scene);
    }

    private void send(int action, int along) {
        var event = MotionEvent.obtain(1L, time += 20, action, across ? along : 80, across ? 80 : along, 0);
        event.setPointerIdForTest(7);
        if (!canvas.onTouchEvent(event)) throw new AssertionError("unhandled contact " + action);
        event.recycle();
    }

    // Moves the content by this many points. The first 16 px clear the touch slop.
    private void drag(int by) {
        send(ACTION_DOWN, 240);
        send(ACTION_MOVE, 240 - (by < 0 ? -16 : 16) - 2 * by);
    }

    private void swipe(int by) {
        drag(by);
        send(ACTION_UP, 240 - (by < 0 ? -16 : 16) - 2 * by);
    }

    private void settle() {
        var frame = canvas.frameForTest;
        canvas.frameForTest = null;
        if (frame != null) frame.run();
    }

    private void write(float left) {
        scene.setRevision(scene.getRevision() + 1);
        var request = SceneMetadataKt.readScrollRequest(scene, shelf, 4, ByteBuffer.allocate(4).putFloat(left).flip());
        SceneMetadataKt.applyScrollBounds(shelf, null, request, false);
    }

    private void publish() {
        canvas.syncGesturesFromScene$main();
        canvas.postsForTest = new ArrayList<>();
        canvas.applyAuthoredScroll$main();
        canvas.onSceneUpdated();
        var posts = canvas.postsForTest;
        canvas.postsForTest = null;
        posts.forEach(Runnable::run);
    }

    private void expect(float offset, String... expected) {
        float at = across ? shelf.getScrollX() : shelf.getScrollY();
        if (at != offset) throw new AssertionError("rests at " + at + ", not " + offset);
        if (!heard.equals(List.of(expected))) throw new AssertionError("heard " + heard + ", not " + List.of(expected));
        heard.clear();
    }

    private static SnapChangesTest shelf(String cards) {
        return new SnapChangesTest(true, cards);
    }

    static void run() {
        for (int kind = 0; kind < 3; kind++) {
            // Across, down, and down in a list that sends its own `scrollend`.
            var app = new SnapChangesTest(kind == 0, "ABCD");
            if (kind == 2) app.place();
            app.swipe(60);
            app.settle();
            app.expect(108, "B", "rest");
            app.swipe(20);
            app.settle();
            app.expect(108, "rest");
        }

        // A finger stops the shelf on its way to C and takes it back.
        var turned = shelf("ABCD");
        turned.swipe(60);
        turned.settle();
        turned.expect(108, "B", "rest");
        turned.swipe(90);
        turned.expect(198);
        turned.drag(-80);
        turned.expect(turned.shelf.getScrollX());
        turned.send(ACTION_UP, 416);
        turned.settle();
        turned.expect(108, "rest");

        // B keeps its element when a card goes in before it. Only its stop moves.
        var inserted = shelf("ABCD");
        inserted.swipe(60);
        inserted.settle();
        inserted.expect(108, "B", "rest");
        inserted.cards("ANBCD");
        inserted.canvas.onSceneUpdated();
        inserted.expect(108);
        inserted.swipe(100);
        inserted.settle();
        inserted.expect(264, "rest");
        inserted.cards("ANCD");
        inserted.canvas.onSceneUpdated();
        inserted.expect(264);
        inserted.swipe(10);
        inserted.settle();
        inserted.expect(264, "C", "rest");

        // The first cards arrive after the shelf. They are no change.
        var late = shelf("");
        late.cards("ABCD");
        late.canvas.onSceneUpdated();
        late.swipe(20);
        late.settle();
        late.expect(0, "rest");

        // The last cards all rest at the end of the shelf. The first of them wins.
        var end = shelf("ABCDEF");
        end.cards("ABCDEF", 60, 3);
        end.canvas.onSceneUpdated();
        end.swipe(170);
        end.settle();
        end.expect(180, "E", "rest");
        var right = shelf("ABCDEF");
        right.cards("ABCDEF", 60, 3);
        right.shelf.setLeftward(true);
        right.shelf.setScrollX(180);
        right.canvas.onSceneUpdated();
        right.swipe(-170);
        right.settle();
        right.expect(0, "B", "rest");

        // 20 points of padding on the left. The start of B then rests at 136.
        var padded = shelf("ABCD");
        padded.port(true, 20);
        padded.cards("ABCD", 144, 1);
        padded.canvas.onSceneUpdated();
        padded.swipe(100);
        padded.settle();
        padded.expect(136, "B", "rest");

        // Without `mandatory`, a shelf can rest far from every card.
        var free = shelf("AZ");
        free.port(false, 0);
        free.shelf.setContentWidth(2000);
        free.canvas.onSceneUpdated();
        free.swipe(400);
        free.settle();
        free.expect(400, "none", "rest");
        // The app heard `none`, so a card that moves near the shelf is news at the next rest.
        free.cards("ABCZ");
        free.shelf.setContentWidth(2000);
        free.canvas.onSceneUpdated();
        free.expect(400);
        free.swipe(10);
        free.settle();
        free.expect(420, "Z", "rest");

        // An offset that arrives with a new shelf is its start. A later one is a movement.
        var written = shelf("ABCD");
        written.shelf.setGeneration(written.shelf.getGeneration() + 1);
        written.write(108);
        written.publish();
        written.expect(108, "rest");
        written.write(264);
        written.publish();
        written.expect(264, "C", "rest");

        // A shelf that jumps during a drag on another one rests when the drag does.
        var beside = shelf("ABCD");
        beside.drag(60);
        beside.write(108);
        beside.publish();
        beside.expect(108);
        beside.send(ACTION_UP, 104);
        beside.settle();
        beside.expect(108, "B", "rest");

        // A wheel turns in steps and has settled 120 ms after the last one.
        var wheel = new SnapChangesTest(false, "ABCD");
        while (wheel.shelf.getScrollY() < 60) {
            var step = MotionEvent.obtain(1L, 20, ACTION_SCROLL, 80, 80, 0);
            step.wheelForTest = -1;
            if (!CanvasScrollKt.scrollByWheel(wheel.canvas, step, false)) throw new AssertionError("wheel step");
        }
        wheel.expect(wheel.shelf.getScrollY());
        wheel.canvas.getWheelEnd$main().run();
        wheel.settle();
        wheel.expect(108, "B", "rest");

        VelocityTracker.yForTest.clear();
        System.out.println("SnapChangesTest passed");
    }
}
