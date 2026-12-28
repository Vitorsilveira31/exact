package exact.android;

import android.content.res.AssetManager;
import android.view.MotionEvent;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

// How each reveal with `then=` ends, on the production canvases of a page and of a sheet above it.
// The page has two lists of ten rows 100 high. The sheet has one.
final class RevealResultsTest {
    private static final int FIRST = 10;
    private static final int SECOND = 30;
    private static final int SHEET = 50;

    private final CanvasHandoffTest.ScrollContext context = new CanvasHandoffTest.ScrollContext();
    private final SceneState scene = new SceneState();
    private final List<String> answers = new ArrayList<>();
    private final ExactCanvasView page;
    private ExactCanvasView sheet;
    private long time;

    private RevealResultsTest() {
        context.getResources().getDisplayMetrics().density = 1f;
        var root = new SceneNode(1);
        root.setWidth(400);
        root.setHeight(700);
        scene.getNodes().put(1, root);
        scene.setRoots(new int[]{1});
        root.setChildren(new int[]{FIRST, SECOND});
        list(FIRST, 1, 0);
        list(SECOND, 1, 300);
        page = canvas();
    }

    private ExactCanvasView canvas() {
        var canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    if (kind == 61) answers.add(value);
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
        canvas.onSceneUpdated();
        return canvas;
    }

    private void list(int id, int parent, int y) {
        var list = new SceneNode(id);
        list.setKind(KIND_SCROLL);
        list.setFlags(FLAG_SCROLLS);
        list.setParentId(parent);
        list.setY(y);
        list.setWidth(300);
        list.setHeight(200);
        list.setContentWidth(300);
        list.setContentHeight(1000);
        list.scrollFlags = 16;
        var rows = new int[10];
        for (int i = 0; i < rows.length; i++) {
            var row = new SceneNode(rows[i] = id + 1 + i);
            row.setParentId(id);
            row.setY(i * 100);
            row.setWidth(300);
            row.setHeight(100);
            scene.getNodes().put(row.getId(), row);
        }
        list.setChildren(rows);
        scene.getNodes().put(id, list);
    }

    /** The first list has to rest at the start of a row. */
    private void stops() {
        scene.readSnap$main(FIRST, 32, ByteBuffer.allocate(18).put((byte) 2).put((byte) 1).putFloat(0).putFloat(0)
                .putFloat(0).putFloat(0).flip());
        for (int i = 0; i < 10; i++) {
            scene.readSnap$main(FIRST + 1 + i, 64, ByteBuffer.allocate(23).putInt(FIRST).put((byte) 0).put((byte) 1)
                    .put((byte) 0).putFloat(0).putFloat(i * 100).putFloat(300).putFloat(100).flip());
        }
    }

    private void openSheet() {
        var root = new SceneNode(2);
        root.setParentId(1);
        root.setFlags(FLAG_DIALOG_ROOT);
        root.setWidth(400);
        root.setHeight(700);
        root.setChildren(new int[]{SHEET});
        scene.getNodes().put(2, root);
        node(1).setChildren(new int[]{FIRST, SECOND, 2});
        list(SHEET, 2, 0);
        sheet = canvas();
        sheet.setRenderRootOverride(2);
    }

    /** As the dialog host answers for the root of a canvas, which is zero for the page. */
    private boolean inFront(int root) { return root == (sheet == null ? 0 : 2); }

    private SceneNode node(int id) { return scene.getNodes().get(id); }

    private static int[] ticket(int ticket) { return new int[]{ticket, 16, 0, 0, 0, 0}; }

    private static int[] missing(int ticket) { return new int[]{ticket, 16, 1, 0, 0, 0}; }

    /** Row `i` of a list at the start of it. */
    private static int[] reveal(int list, int i, boolean smooth) {
        return new int[]{list + 1 + i, 1, 0, 3, smooth ? 1 : 0, 0};
    }

    /** One batch of commands, as the activity hands it to both canvases. */
    private void run(int[]... rows) {
        var wire = ByteBuffer.allocate(8 + 24 * rows.length).order(ByteOrder.LITTLE_ENDIAN);
        wire.putInt(0x45585256).putInt(rows.length);
        for (var row : rows) for (int word : row) wire.putInt(word);
        var commands = SceneCommandsKt.readSceneCommands(wire.flip());
        for (var canvas : sheet == null ? List.of(page) : List.of(page, sheet)) {
            commands.position(0);
            CanvasScrollKt.revealRows(canvas, commands, true, this::inFront);
        }
        expect(answers.isEmpty(), "an answer inside the batch");
    }

    private void frame(boolean halfway) {
        context.halfway = halfway;
        for (var canvas : sheet == null ? List.of(page) : List.of(page, sheet)) {
            var due = List.copyOf(canvas.framesForTest);
            canvas.framesForTest.clear();
            due.forEach(Runnable::run);
        }
    }

    private void touch(int action, int y) {
        var event = MotionEvent.obtain(1L, time += 20, action, 80, y, 0);
        event.setPointerIdForTest(7);
        page.onTouchEvent(event);
        event.recycle();
    }

    private void expect(boolean ok, String message) {
        if (!ok) throw new AssertionError(message + ": first " + node(FIRST).getScrollY()
                + ", second " + node(SECOND).getScrollY() + ", answers " + answers);
    }

    private void answered(String... expected) {
        for (int i = 0; i < 24; i++) frame(false);
        expect(answers.equals(List.of(expected)), "expected " + List.of(expected));
        expect(page.framesForTest.isEmpty(), "the frames go on");
        answers.clear();
    }

    static void run() {
        var app = new RevealResultsTest();
        app.run(ticket(1), reveal(FIRST, 0, true));
        app.answered("1 unchanged");
        app.run(ticket(2), reveal(FIRST, 4, false));
        app.answered("2 arrived");
        app.expect(app.node(FIRST).getScrollY() == 400, "the row is not in its place");
        app.run(missing(3));
        app.answered("3 removed");

        // A glide answers once it has landed. The command after it leaves it alone.
        app.run(ticket(4), reveal(FIRST, 7, true), missing(5));
        for (int i = 0; i < 6; i++) app.frame(true);
        app.expect(app.answers.equals(List.of("5 removed")), "an answer on the way");
        app.answers.clear();
        app.answered("4 arrived");
        app.expect(app.node(FIRST).getScrollY() == 700, "the glide missed its row");

        // The next reveal of the list takes over, with an action of its own or without one.
        app.run(ticket(6), reveal(FIRST, 1, true));
        app.frame(true);
        app.run(ticket(7), reveal(FIRST, 5, true));
        app.answered("6 superseded", "7 arrived");
        app.run(ticket(8), reveal(FIRST, 1, true));
        app.frame(true);
        app.run(reveal(FIRST, 5, true));
        app.answered("8 superseded");
        app.run(ticket(9), reveal(FIRST, 2, false), ticket(10), reveal(FIRST, 3, false));
        app.answered("9 arrived", "10 arrived");

        // One scroller drives the canvas. The first list lands when the second one takes it.
        app.run(ticket(11), reveal(FIRST, 6, true));
        app.frame(true);
        app.run(ticket(12), reveal(SECOND, 6, true));
        app.answered("11 arrived", "12 arrived");

        // A finger stops the list, whether it moves on or not.
        for (boolean drags : new boolean[]{false, true}) {
            var stopped = new RevealResultsTest();
            stopped.run(ticket(1), reveal(FIRST, 7, true));
            stopped.frame(true);
            stopped.touch(ACTION_DOWN, 150);
            if (drags) stopped.touch(ACTION_MOVE, 90);
            if (drags) stopped.frame(true);
            stopped.touch(ACTION_UP, drags ? 90 : 150);
            stopped.answered("1 interrupted");
        }

        // A finger that rests on a list with stops takes it too, before it lifts.
        var held = new RevealResultsTest();
        held.stops();
        held.run(ticket(1), reveal(FIRST, 7, true));
        held.frame(true);
        held.touch(ACTION_DOWN, 150);
        held.answered("1 interrupted");
        held.touch(ACTION_UP, 150);
        held.answered();
        held.expect(held.node(FIRST).getScrollY() % 100 == 0, "the list rests off its stops");

        // A drag keeps the list that a reveal asks for.
        var dragged = new RevealResultsTest();
        dragged.touch(ACTION_DOWN, 150);
        dragged.touch(ACTION_MOVE, 90);
        dragged.run(ticket(1), reveal(FIRST, 7, true));
        dragged.answered("1 interrupted");

        // The target or its page goes away on the way there.
        var retired = new RevealResultsTest();
        retired.run(ticket(1), reveal(FIRST, 7, true));
        retired.frame(true);
        retired.scene.getNodes().remove(FIRST + 8);
        retired.answered("1 removed");
        retired.run(ticket(2), reveal(SECOND, 7, true));
        retired.frame(true);
        retired.node(1).setFlags(FLAG_COVERED);
        retired.answered("2 removed");
        retired.run(ticket(3), reveal(SECOND, 1, false));
        retired.answered("3 removed");

        // Both canvases read a ticket. The one that shows the target answers it.
        var modal = new RevealResultsTest();
        modal.openSheet();
        modal.run(ticket(1), reveal(SHEET, 4, true));
        modal.expect(modal.page.framesForTest.size() == 1, "looks that wait: " + modal.page.framesForTest.size());
        modal.answered("1 arrived");
        modal.run(ticket(2), reveal(SHEET, 4, true));
        modal.answered("2 unchanged");

        // A target behind a modal sheet counts as removed, and so does one in a sheet that closes.
        modal.run(ticket(3), reveal(FIRST, 4, false));
        modal.answered("3 removed");
        modal.run(ticket(4), reveal(SHEET, 0, true));
        modal.frame(true);
        modal.sheet = null;
        modal.answered("4 removed");
        modal.run(ticket(5), reveal(FIRST, 7, true));
        modal.frame(true);
        modal.openSheet();
        modal.answered("5 removed");
    }
}
