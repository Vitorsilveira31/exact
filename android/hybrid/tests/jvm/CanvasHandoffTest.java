package exact.android;

import android.content.res.AssetManager;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.VelocityTracker;
import android.view.accessibility.AccessibilityNodeInfo;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

// Exercise hit testing, gesture arbitration, scroll reports and release on the production canvas.
final class CanvasHandoffTest extends CanvasDragTest {
    public static void main(String[] args) {
        ListPlacementTest.replay(scene -> {
            var context = new ScrollContext();
            context.getResources().getDisplayMetrics().density = 1f;
            var view = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                    new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                    (r, i, g) -> Unit.INSTANCE, (i, y) -> Unit.INSTANCE,
                    (r, i, g, k, v) -> Unit.INSTANCE, () -> Unit.INSTANCE);
            view.setSizeForTest(400, 700);
            view.syncGesturesFromScene$main();
            return (action, x, y) -> {
                var event = MotionEvent.obtain(1L, 20L, action, x, y, 0);
                if (!view.onTouchEvent(event)) throw new AssertionError("unhandled touch " + action);
                event.recycle();
                return Unit.INSTANCE;
            };
        });
    }

    CanvasHandoffTest() {
        this(true);
    }

    CanvasHandoffTest(boolean sheetGesture) {
        super(sheetGesture);
    }

    void enableSnap() {
        boolean across = list.getReportsScrollX();
        scene.readSnap$main(3, 32, ByteBuffer.allocate(18).put((byte) (across ? 1 : 2)).put((byte) 1)
                .putFloat(0).putFloat(0).putFloat(0).putFloat(0).flip());
        snapArea(4, 100, false);
    }

    private void snapArea(int id, int offset, boolean always) {
        boolean across = list.getReportsScrollX();
        scene.readSnap$main(id, 64, ByteBuffer.allocate(23).putInt(3)
                .put((byte) (across ? 1 : 0)).put((byte) (across ? 0 : 1)).put((byte) (always ? 1 : 0))
                .putFloat(offset).putFloat(offset).putFloat(40).putFloat(40).flip());
    }

    private void scrollFrame(boolean halfway) {
        var frame = canvas.frameForTest;
        expect(frame != null, "missing scroll frame");
        canvas.frameForTest = null;
        context.halfway = halfway;
        frame.run();
    }

    private void horizontalDrag(int distance) {
        int x = 300 - 16 - distance;
        sendAt(ACTION_DOWN, 7, 300, 300, -1, 0, 0, 0);
        sendAt(ACTION_MOVE, 7, x, 300, -1, 0, 0, 0);
        sendAt(ACTION_UP, 7, x, 300, -1, 0, 0, 0);
    }

    private void interruptedHorizontalSnap() {
        list.setContentWidth(700);
        list.scrollFlags = 2;
        enableSnap();
        snapArea(4, 100, true);
        snapArea(5, 200, true);
        horizontalDrag(40);
        scrollFrame(true);
        expect(list.getScrollX() == 70 && canvas.frameForTest != null, "halfway to the first stop");
        horizontalDrag(180);
        scrollFrame(false);
        expect(list.getScrollX() == 200, "second horizontal stop");
    }

    // The end of each movement carries the offset that says whether Delete shows.
    private void rowSwipe() {
        list.setContentHeight(700);
        list.setContentWidth(496);
        list.scrollFlags = 2 | 16;
        enableSnap();
        snapArea(4, 0, false);
        snapArea(5, 400, false);
        horizontalDrag(20);
        scrollFrame(false);
        expect(rests.equals(List.of("0.0/96.0")), "a short drag goes back " + rests);
        horizontalDrag(80);
        expect(rests.size() == 1, "said that Delete shows while it moved " + rests);
        scrollFrame(false);
        expect(rests.equals(List.of("0.0/96.0", "96.0/96.0")), "Delete shows " + rests);
        sendAt(ACTION_DOWN, 7, 300, 300, -1, 0, 0, 0);
        sendAt(ACTION_UP, 7, 300, 300, -1, 0, 0, 0);
        expect(rests.size() == 2 && list.getScrollX() == 96, "a tap left the row as it was " + rests);
        sendAt(ACTION_DOWN, 7, 200, 300, -1, 0, 0, 0);
        sendAt(ACTION_MOVE, 7, 296, 300, -1, 0, 0, 0);
        sendAt(ACTION_UP, 7, 296, 300, -1, 0, 0, 0);
        scrollFrame(false);
        expect(rests.equals(List.of("0.0/96.0", "96.0/96.0", "0.0/96.0")), "Delete is hidden " + rests);
        horizontalDrag(80);
        scrollFrame(false);
        // The app closes a row that it keeps by writing the offset.
        rests.clear();
        write(list, 4, 0);
        expect(rests.equals(List.of("0.0/96.0")), "a written offset owes one end " + rests);
    }

    /** A row 48 high whose content is the element {@code 10 * id} and whose Delete the next one. */
    private SceneNode swipeRow(int id, int y, boolean leftward) {
        var row = new SceneNode(id);
        row.setParentId(3);
        row.setKind(KIND_SCROLL);
        row.setFlags(FLAG_SCROLLS | FLAG_SWIPE_ROW | (leftward ? FLAG_LAYOUT_RTL : 0));
        row.scrollFlags = 2 | 16;
        row.setY(y);
        row.setWidth(400);
        row.setHeight(48);
        row.setContentWidth(496);
        row.setContentHeight(48);
        row.setChildren(new int[]{10 * id, 10 * id + 1});
        row.setLeftward(leftward);
        row.setTravelX(96);
        row.setScrollX(leftward ? 96 : 0);
        scene.getNodes().put(id, row);
        scene.readSnap$main(id, 32, ByteBuffer.allocate(18).put((byte) 1).put((byte) 1)
                .putFloat(0).putFloat(0).putFloat(0).putFloat(0).flip());
        for (int child : row.getChildren()) {
            boolean delete = child != 10 * id;
            var node = new SceneNode(child);
            node.setParentId(id);
            node.setFlags(FLAG_PRESSABLE);
            node.setX(delete ? leftward ? 0 : 400 : leftward ? 96 : 0);
            node.setWidth(delete ? 96 : 400);
            node.setHeight(48);
            if (delete) node.setBgColor(0xffff0000);
            scene.getNodes().put(child, node);
            scene.readSnap$main(child, 64, ByteBuffer.allocate(23).putInt(id).put((byte) 1).put((byte) 0).put((byte) 0)
                    .putFloat(node.getX()).putFloat(0).putFloat(node.getWidth()).putFloat(48).flip());
        }
        return row;
    }

    private void tap(int x, int y) {
        sendAt(ACTION_DOWN, 7, x, y, -1, 0, 0, 0);
        sendAt(ACTION_UP, 7, x, y, -1, 0, 0, 0);
    }

    private void dragRow(int y, int from, int to) {
        sendAt(ACTION_DOWN, 7, from, y, -1, 0, 0, 0);
        sendAt(ACTION_MOVE, 7, to, y, -1, 0, 0, 0);
    }

    private void lift(int y, int x) {
        sendAt(ACTION_UP, 7, x, y, -1, 0, 0, 0);
        scrollFrame(false);
    }

    private void said(String step, String... expected) {
        expect(said.equals(List.of(expected)), step + " " + said);
        expect(canvas.frameForTest == null, step + " and still moves");
        said.clear();
    }

    /** A row closes once when another one opens or a tap lands elsewhere (LLP 1263.004 D14). */
    private void openRowCloses(boolean leftward) {
        int closed = leftward ? 96 : 0, open = 96 - closed;
        int left = leftward ? 200 : 300, right = leftward ? 296 : 204, button = leftward ? 40 : 360;
        String opened = open + ".0/96.0", shut = closed + ".0/96.0";
        list.setFlags(FLAG_SCROLLS);
        list.setChildren(new int[]{5, 6});
        var first = swipeRow(5, 0, leftward);
        var second = swipeRow(6, 100, leftward);

        tap(200, 400);
        said("a tap with no open row moves none");
        dragRow(20, left, right);
        lift(20, right);
        said("the first row opens", "5:" + opened);

        // The first row closes while the finger still holds the second.
        dragRow(120, left, right);
        scrollFrame(true);
        expect(said.isEmpty() && first.getScrollX() == 48, "the first row glides " + first.getScrollX());
        scrollFrame(false);
        said("the first row closes under the drag", "5:" + shut);
        lift(120, right);
        said("the second row stays open", "6:" + opened);
        expect(first.getScrollX() == closed && second.getScrollX() == open, "one row is open");

        // A page that scrolls keeps the row, as on iOS.
        list.setContentHeight(1000);
        dragRow(400, 80, 80);
        sendAt(ACTION_MOVE, 7, 80, 360, -1, 0, 0, 0);
        sendAt(ACTION_UP, 7, 80, 360, -1, 0, 0, 0);
        said("a vertical drag closes no row");
        list.setScrollY(0);

        tap(200, 400);
        scrollFrame(false);
        said("a tap on the page closes the row", "6:" + shut);

        // The tap still reaches what it hits, and only an open row's own Delete.
        dragRow(20, left, right);
        lift(20, right);
        tap(button, 120);
        scrollFrame(false);
        said("a tap beside another row's hidden Delete", "5:" + opened, "press 60", "5:" + shut);
        dragRow(20, left, right);
        lift(20, right);
        tap(button, 20);
        said("Delete leaves its row to the app", "5:" + opened, "press 51");
        tap(200, 20);
        scrollFrame(false);
        said("a tap on the row's own content closes it", "press 50", "5:" + shut);

        // The app or the finger can take the closing row over. An offset counts from the closed end.
        for (int offset : new int[]{0, 24}) {
            dragRow(20, left, right);
            lift(20, right);
            tap(200, 400);
            scrollFrame(true);
            write(first, 4, leftward ? -offset : offset);
            int at = leftward ? 96 - offset : offset;
            expect(first.getScrollX() == at, "the glide moved a written offset " + first.getScrollX());
            said("a written offset ends the glide", "5:" + opened, "5:" + at + ".0/96.0");
            first.setScrollX(closed);
        }
        dragRow(20, left, right);
        lift(20, right);
        tap(200, 400);
        scrollFrame(true);
        said.clear();
        dragRow(20, left, right);
        expect(canvas.frameForTest == null, "the row left the finger");
        // The drag went on from the halfway point and reached the end, so nothing is left to settle.
        sendAt(ACTION_UP, 7, right, 20, -1, 0, 0, 0);
        said("the finger opens it again", "5:" + opened);

        // The row that leaves while it closes has no end of its own.
        tap(200, 400);
        list.setChildren(new int[]{6});
        scene.getNodes().remove(5);
        canvas.onSceneUpdated();
        scrollFrame(false);
        said("a row that is gone says nothing");
    }

    /** An open row also closes when what takes over is no touch on the canvas, or nothing may move. */
    private void openRowClosesFromElsewhere() {
        list.setFlags(FLAG_SCROLLS);
        list.setChildren(new int[]{5, 6, 7, 8});
        swipeRow(5, 0, false);
        var second = swipeRow(6, 100, false);
        for (int id : new int[]{7, 8}) {
            var other = new SceneNode(id);
            other.setParentId(3);
            other.setKind(id == 7 ? KIND_FIELD : KIND_NATIVE_VIEW);
            other.setY(id * 40);
            other.setWidth(120);
            other.setHeight(40);
            scene.getNodes().put(id, other);
        }
        scene.getEditableIds().add(7);
        scene.setTrackNativeViews(true);
        String shut = "5:0.0/96.0";

        openFirst();
        var step = MotionEvent.obtain(1L, time, ACTION_SCROLL, 80, 120, 0);
        step.sidewaysWheelForTest = 1;
        expect(CanvasScrollKt.scrollByWheel(canvas, step, false) && second.getScrollX() > 0, "the wheel moves the second row");
        scrollFrame(false);
        said("a wheel on another row", shut);
        canvas.stopScroll$main(true, false);
        second.setScrollX(0);
        said.clear();

        openFirst();
        expect(canvas.getAccessibilityNodeProvider().performAction(6, AccessibilityNodeInfo.ACTION_SCROLL_FORWARD, null),
                "the action moves the second row");
        scrollFrame(false);
        said("an accessibility action on another row", "6:96.0/96.0", shut);
        second.setScrollX(0);

        openFirst();
        expect(TouchedField.takes(this), "the field takes its touch");
        scrollFrame(false);
        said("a touch on a field", shut);

        openFirst();
        var down = MotionEvent.obtain(1L, time, ACTION_DOWN, 30, 340, 0);
        canvas.onTouchEvent(down);
        scrollFrame(false);
        said("a touch on a native view", shut);

        openFirst();
        android.animation.ValueAnimator.enabled = false;
        tap(200, 400);
        android.animation.ValueAnimator.enabled = true;
        said("a tap with animations off", shut);

        // A pending mutation turns Delete off, and a second tap on it is no tap elsewhere.
        openFirst();
        var delete = scene.getNodes().get(51);
        delete.setFlags(FLAG_PRESSABLE | FLAG_DISABLED);
        tap(360, 20);
        said("a disabled Delete keeps its row");
        delete.setFlags(FLAG_PRESSABLE);
        tap(200, 400);
        scrollFrame(false);
        said("a tap on the page", shut);

        // A row can still glide to its stop when something else closes it.
        dragRow(20, 300, 220);
        sendAt(ACTION_UP, 7, 220, 20, -1, 0, 0, 0);
        scrollFrame(true);
        tap(200, 400);
        expect(said.isEmpty(), "a stopped glide is no rest " + said);
        scrollFrame(false);
        said("a tap during the glide", shut);
        dragRow(20, 300, 220);
        sendAt(ACTION_UP, 7, 220, 20, -1, 0, 0, 0);
        expect(TouchedField.takes(this) && !canvas.isScrolling$main(), "the row leaves the finger's scroller");
        scrollFrame(false);
        said("a touch on a field during the glide", shut);
    }

    // A host without editors loads the class around this one.
    private static final class TouchedField {
        static boolean takes(CanvasHandoffTest test) {
            var root = new FieldScrollLayout(test.context);
            var host = new ExactFieldHost(test.context, "test", root, test.scene, test.canvas, () -> true, null,
                    (i, r, g, v, s, done) -> {}, (i, r, g, v, s, done) -> {},
                    (i, r, g, focus) -> Unit.INSTANCE, () -> false);
            var edit = new GrowingEditText(test.context);
            root.addView(edit);
            edit.setPositionForTest(0, 280);
            var field = host.new FieldBinding(7, edit, null);
            host.bindings.put(7, field);
            return field.acceptDown(MotionEvent.obtain(1L, test.time, ACTION_DOWN, 30, 15, 0));
        }
    }

    private void openFirst() {
        dragRow(20, 300, 204);
        lift(20, 204);
        said("the first row opens", "5:96.0/96.0");
    }

    private void write(SceneNode node, int axis, float offset) {
        scene.setRevision(scene.getRevision() + 1);
        var write = SceneMetadataKt.readScrollRequest(scene, node, axis, ByteBuffer.allocate(4).putFloat(offset).flip());
        SceneMetadataKt.applyScrollBounds(node, null, write, false);
        canvas.applyAuthoredScroll$main();
        canvas.onSceneUpdated();
    }

    // An offset that the app writes while another scroller moves ends with that movement.
    private void writeDuringScroll(boolean wheel) {
        list.scrollFlags = 0;
        var row = new SceneNode(5);
        row.setParentId(3);
        row.setKind(KIND_SCROLL);
        row.setFlags(FLAG_SCROLLS);
        row.setY(600);
        row.setWidth(400);
        row.setHeight(48);
        row.setContentWidth(496);
        row.setContentHeight(48);
        row.scrollFlags = 2 | 16;
        row.setScrollX(96);
        list.setChildren(new int[]{5});
        scene.getNodes().put(5, row);
        if (wheel) wheel(-40);
        else {
            owner(ACTION_DOWN, 316);
            owner(ACTION_MOVE, 260);
        }
        write(row, 4, 0);
        expect(rests.isEmpty() && list.getScrollY() == 40, "said an end while the list moved " + rests);
        if (wheel) canvas.stopScroll$main(true, false);
        else canvas.cancelActiveInteractionForPredictiveBack$main();
        expect(rests.equals(List.of("0.0/96.0")), "the stop lost the row's end " + rests);
    }

    private void writeStopsItsOwnScroll(boolean wheel) {
        list.scrollFlags = 16;
        VelocityTracker.yForTest.put(7, -1200f);
        if (wheel) wheel(-40);
        else {
            drag();
            owner(ACTION_UP, 260);
            expect(canvas.frameForTest != null, "missing fling");
        }
        write(list, 8, 10);
        expect(rests.equals(List.of("10.0/300.0")), "a written offset owes one end " + rests);
    }

    // A wheel run counts the stops from its own start, not from the start of an earlier drag.
    private void wheelAfterSnappedDrag() {
        list.setContentHeight(1600);
        enableSnap();
        for (int i = 0; i < 4; i++) snapArea(4 + i, i * 100, true);
        VelocityTracker.yForTest.put(7, -1200f);
        drag();
        owner(ACTION_UP, 260);
        scrollFrame(false);
        expect(list.getScrollY() == 100, "stop of the drag");
        wheel(-130);
        expect(list.getScrollY() == 230, "wheel step");
        canvas.getWheelEnd$main().run();
        scrollFrame(false);
        expect(list.getScrollY() == 200, "stop of the wheel");
    }

    private enum Interruption { FLICK, TAP, REVERSE, WRITE, ACCESSIBILITY, COAST }

    private void interruptedSnap(Interruption action) {
        list.setContentHeight(1600);
        enableSnap();
        snapArea(4, 100, true);
        snapArea(5, 200, true);
        snapArea(6, 300, true);
        snapArea(7, 0, true);
        if (action == Interruption.COAST) scene.removeSnap$main(3);
        VelocityTracker.yForTest.put(7, -1200f);
        drag();
        owner(ACTION_UP, 260);
        scrollFrame(true);
        expect(list.getScrollY() == (action == Interruption.COAST ? 190 : 70)
                && canvas.frameForTest != null, "missing intermediate frame");
        if (action == Interruption.COAST) enableSnap();
        if (action == Interruption.TAP) freshTap();
        owner(ACTION_DOWN, 316);
        if (action == Interruption.WRITE) {
            var row = ByteBuffer.allocate(4).putFloat(70).flip();
            var write = SceneMetadataKt.readScrollRequest(scene, list, 8, row);
            SceneMetadataKt.applyScrollBounds(list, null, write, false);
            canvas.applyAuthoredScroll$main();
        }
        if (action == Interruption.ACCESSIBILITY) {
            var ax = canvas.getAccessibilityNodeProvider();
            expect(ax.performAction(3, AccessibilityNodeInfo.ACTION_SCROLL_FORWARD, null)
                    && ax.performAction(3, AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD, null)
                    && list.getScrollY() == 70, "page away and back");
        }
        boolean reverse = action == Interruption.REVERSE;
        if (reverse) VelocityTracker.yForTest.put(7, 1200f);
        int y = reverse ? 372 : 260;
        owner(ACTION_MOVE, y);
        owner(ACTION_UP, y);
        scrollFrame(false);
        int expected = switch (action) {
            case FLICK, COAST -> 200;
            case REVERSE -> 0;
            default -> 100;
        };
        expect(list.getScrollY() == expected, "wrong stop after " + action);
    }

    private void finishFrame(float at) {
        var task = canvas.frameForTest;
        expect(task != null && reports.isEmpty(), "expected pending frame");
        canvas.frameForTest = null;
        task.run();
        settled(at);
        freshTap();
    }

    private void snapAfterCancel() {
        enableSnap();
        retire();
        send(ACTION_CANCEL, 11, 100, -1, 0);
        finishFrame(100);
    }

    private void horizontalSnap() {
        list.setContentWidth(700);
        list.scrollFlags = 2;
        enableSnap();
        owner(ACTION_DOWN, 300);
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 300, 11, 200);
        sendAt(ACTION_MOVE, 11, 90, 100, 7, 24, 300, 0);
        expect(list.getScrollX() == 40 && list.getScrollY() == 0, "owner axis");
        sendAt(ACTION_POINTER_UP | (1 << 8), 11, 90, 100, 7, 24, 300, 0);
        send(ACTION_CANCEL, 11, 100, -1, 0);
        finishFrame(100);
    }

    private void smoothRevealInSheet() {
        presentSheetOverCoveredPage();
        list.scrollFlags = (byte) 128; // Windowed lists start within a quarter viewport of the row.
        var row = new SceneNode(5);
        row.setParentId(3);
        row.setWidth(100);
        row.setHeight(32);
        row.setY(240);
        list.setChildren(new int[]{5});
        scene.getNodes().put(5, row);
        var batch = ByteBuffer.allocate(24).putInt(5).putInt(1).putInt(0).putInt(0).putInt(1).putInt(0);
        CanvasScrollKt.revealRows(canvas, batch.flip(), true, null);
        var frame = canvas.frameForTest;
        expect(frame != null && list.getScrollY() == 65, "missing sheet glide");
        row.setY(254);
        canvas.onSceneUpdated();
        expect(canvas.frameForTest == frame && reports.isEmpty(), "sheet glide retired before its frame");
        canvas.frameForTest = null;
        frame.run();
        expect(list.getScrollY() == 254 && reports.equals(List.of(254f)) && canvas.frameForTest == null,
                "the sheet must settle once at the remeasured row " + reports);
    }

    private void sheetOverCoveredPage() {
        var sheet = presentSheetOverCoveredPage();
        drag();
        sheet.setFlags(FLAG_DIALOG_ROOT | FLAG_COVERED);
        canvas.onSceneUpdated();
        owner(ACTION_MOVE, 220);
        owner(ACTION_UP, 220);
        expect(list.getScrollY() == 40 && moves.equals(List.of(40f)),
                "a covered sheet kept scrolling");
    }

    static CanvasContactTest contact() {
        var f = new CanvasHandoffTest(false);
        return new CanvasContactTest(f.canvas, f.scene, f.list, f.reports, f.commits);
    }

    private void sheetRemovedBeforeLift() {
        drag();
        send(ACTION_POINTER_DOWN, 11, 100, 7, 260);
        registerSheet(false);
        send(ACTION_MOVE, 11, 100, 7, 260);
        expect(moves.equals(List.of(40f)), "stationary owner after removal");
        send(ACTION_POINTER_UP | (1 << 8), 11, 100, 7, 260);
        settled(40);
        send(ACTION_MOVE, 11, 20, -1, 0);
        send(ACTION_UP, 11, 20, -1, 0);
        settled(40);
        freshTap();
    }

    private void sheetReplacedDuringDrag() {
        enableSnap();
        drag();
        send(ACTION_POINTER_DOWN, 11, 100, 7, 260);
        registerSheet(false);
        registerSheet(true);
        send(ACTION_POINTER_UP | (1 << 8), 11, 100, 7, 260);
        send(ACTION_MOVE, 11, 60, -1, 0);
        send(ACTION_CANCEL, 11, 60, -1, 0);
        // Sheet coordinates are relative to its center at y=350.
        expect(Native.received.equals(List.of("7:0:-34", "7:3:-90")),
                "duplicate sheet input " + Native.received);
        settlesOnItsStop();
    }

    private void interruptedAfterRemoval() {
        drag();
        registerSheet(false);
        settled(40);
        // A new DOWN can replace the old stream without a final UP.
        freshTap();
        settled(40);
    }

    private void replaceDraggingList(boolean pending) {
        registerSheet(false);
        if (pending) list.setQuietHi(30);
        owner(ACTION_DOWN, 316);
        owner(ACTION_MOVE, 260);
        expect(list.getScrollY() == 40 && reports.equals(pending ? List.of(40f) : List.of()), "initial drag");
        scene.setRevision(scene.getRevision() + 1);
        list.setInputToken$main(null);
        var write = SceneMetadataKt.readScrollRequest(scene, list, 8, ByteBuffer.allocate(4).putFloat(120).flip());
        expect(SceneMetadataKt.applyScrollBounds(list, null, write, false), "missing replacement write");
        canvas.syncGesturesFromScene$main();
        canvas.applyAuthoredScroll$main();
        canvas.onSceneUpdated();
        if (pending) {
            canvas.onScrollReportComplete(3, false, 0, 300);
            expect(list.getQuietHi() == 30, "old reply silenced replacement write");
        }
        owner(ACTION_UP, 260);
        expect(reports.equals(pending ? List.of(40f, 120f) : List.of(120f)),
                "retired drag erased replacement write " + reports);
        canvas.onScrollReportComplete(3, false, 0, 200);
        expect(list.getQuietHi() == 200, "lost reply for new list");
        freshTap();
    }

    private void sheetRemovedWithScrollWrite() {
        drag();
        scene.setRevision(scene.getRevision() + 1);
        SceneMetadataKt.readScrollRequest(scene, list, 8, ByteBuffer.allocate(4).putFloat(120).flip());
        list.setScrollY(120);
        registerSheet(false);
        canvas.onSceneUpdated();
        owner(ACTION_UP, 260);
        expect(reports.isEmpty() && list.getScrollY() == 120 && context.edgeReleases == 4,
                "authored offset reported as a user drag");
        freshTap();
    }

    private void sheetRemovedWithOtherAxisWrite() {
        list.setContentWidth(700);
        drag();
        scene.setRevision(scene.getRevision() + 1);
        SceneMetadataKt.readScrollRequest(scene, list, 4, ByteBuffer.allocate(4).putFloat(120).flip());
        list.setScrollX(120);
        registerSheet(false);
        canvas.onSceneUpdated();
        owner(ACTION_CANCEL, 260);
        settled(40);
        freshTap();
    }

    private void sheetRemovedDuringPress() {
        owner(ACTION_DOWN, 300);
        registerSheet(false);
        owner(ACTION_UP, 300);
        freshTap();
    }

    private void unrelatedSyncDuringDrag() {
        drag();
        send(ACTION_POINTER_DOWN, 11, 100, 7, 260);
        registerSheet(true);
        send(ACTION_MOVE, 11, 50, 7, 240);
        expect(moves.equals(List.of(40f, 60f)) && reports.isEmpty(), "unchanged sheet");
        send(ACTION_POINTER_UP | (1 << 8), 11, 50, 7, 240);
        send(ACTION_UP, 11, 50, -1, 0);
        settled(60);
        freshTap();
    }

    private void sheetRemovedDuringSnap() {
        enableSnap();
        retire();
        registerSheet(false);
        send(ACTION_CANCEL, 11, 100, -1, 0);
        finishFrame(100);
    }

    private void sheetRemovedAfterLift() {
        retire();
        registerSheet(false);
        send(ACTION_MOVE, 11, 80, -1, 0);
        send(ACTION_CANCEL, 11, 100, -1, 0);
        settled(40);
        freshTap();
    }

    private void hiddenPlacementFling(boolean cover) {
        var sent = new ArrayList<ListReport>();
        mountList(sent);
        VelocityTracker.yForTest.put(7, -400f);
        retire();
        send(ACTION_UP, 11, 100, -1, 0);
        var frame = canvas.frameForTest;
        scene.setRevision(scene.getRevision() + 1);
        publishList(12);
        expect(frame != null && list.getScrollY() == 40 && sent.stream().noneMatch(
                r -> r.getCompleted() || Integer.valueOf(7).equals(r.getSequence())),
                "the correction must wait for the fling " + sent);

        var route = scene.getNodes().get(1);
        if (cover) route.setFlags(route.getFlags() | FLAG_COVERED);
        else list.setInert(true);
        canvas.onSceneUpdated();
        var epochs = sent.stream().filter(r -> Integer.valueOf(0).equals(r.getSequence()))
                .map(ListReport::getEpoch).toList();
        var ends = sent.stream().filter(ListReport::getCompleted).map(ListReport::getOffset).toList();
        expect(epochs.equals(List.of(1, 1)) && ends.equals(List.of(40f)) && canvas.frameForTest == null,
                "the hidden list must settle once before the next frame " + sent);
        var rest = sent.get(sent.size() - 1);
        expect(rest.getResting() && list.getScrollY() == 40, "correction before the owner reply");
        scene.getPlacements$main().delivered(scene, rest, null);
        var answers = sent.stream().filter(r -> Integer.valueOf(7).equals(r.getSequence())).toList();
        expect(answers.size() == 1 && !answers.get(0).getCancelled() && answers.get(0).getRun() == 11
                && answers.get(0).getApplied() == 12f && answers.get(0).getOffset() == 52f
                && list.getScrollY() == 52f, "lost or repeated correction " + sent);

        var settled = List.copyOf(sent);
        route.setFlags(route.getFlags() & ~FLAG_COVERED);
        list.setInert(false);
        canvas.onSceneUpdated();
        frame.run();
        expect(sent.equals(settled) && reports.isEmpty() && list.getScrollY() == 52f
                && moves.equals(List.of(40f)) && canvas.frameForTest == null, "late frame moved the list " + sent);
        freshTap();
    }

    /** A finger that turns back while a scene is on its way must not pass in silence. */
    private void turnWhileSceneWaits() {
        var sent = new ArrayList<ListReport>();
        mountList(sent);
        var placement = scene.getPlacements$main();
        placement.begin(scene, 3, new Object());
        list.setQuietLo(20);
        list.setQuietHi(60);
        list.setScrollY(61);
        placement.move(scene, list, false);
        var report = sent.get(sent.size() - 1);
        expect(report.getLive() && report.getOffset() == 61, "the first move " + sent);
        Native.quiet = null;
        list.setScrollY(21);
        placement.delivered(scene, report, report.quiet(1L, DrainOutcome.WITHHELD));
        report = sent.get(sent.size() - 1);
        expect(report.getLive() && report.getOffset() == 21, "the turn " + sent);

        Native.quiet = new float[]{15, 55};
        expect(report.quiet(1L, DrainOutcome.DELTA) == null, "a scene brings its own interval");
        placement.delivered(scene, report, report.quiet(1L, DrainOutcome.IDLE));
        expect(list.getQuietLo() == 15 && list.getQuietHi() == 55, "the interval without a scene");
        Native.quiet = null;
    }

    private void flingAfterLift() {
        VelocityTracker.yForTest.put(7, -400f);
        retire();
        send(ACTION_UP, 11, 100, -1, 0);
        finishFrame(140); // 40 + 400/4, from the owner's velocity alone.
    }

    private void sheetTakeover() {
        enableSnap();
        drag();
        owner(ACTION_MOVE, 300);
        owner(ACTION_MOVE, 320);
        settled(0);
        owner(ACTION_CANCEL, 320);
        settlesOnItsStop();
    }

    private void cancelledOwnerSnap() {
        enableSnap();
        VelocityTracker.yForTest.put(7, -1200f);
        drag();
        send(ACTION_POINTER_DOWN, 11, 100, 7, 260);
        cancelPointer(1, 11, 100, 7, 260);
        send(ACTION_MOVE, 11, 70, -1, 0);
        send(ACTION_UP, 11, 70, -1, 0);
        settlesOnItsStop();
    }

    private void cancelledOwnerFling() {
        VelocityTracker.yForTest.put(7, -400f);
        drag();
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 260, 11, 100);
        cancelPointer(0, 7, 260, 11, 100);
        expect(canvas.frameForTest == null, "cancelled owner started a fling");
        settled(40);
        send(ACTION_CANCEL, 11, 100, -1, 0);
        settled(40);
        freshTap();
    }

    private void cancelledSecondary() {
        VelocityTracker.yForTest.put(7, -400f);
        drag();
        send(ACTION_POINTER_DOWN, 11, 100, 7, 260);
        cancelPointer(0, 11, 100, 7, 260);
        owner(ACTION_MOVE, 250);
        expect(moves.equals(List.of(40f, 50f)) && reports.isEmpty(), "owner drag after secondary cancel");
        owner(ACTION_UP, 250);
        finishFrame(150);
    }

    private void cancelledSheetOwner() {
        owner(ACTION_DOWN, 300);
        owner(ACTION_MOVE, 340);
        send(ACTION_POINTER_DOWN, 11, 100, 7, 340);
        cancelPointer(1, 11, 100, 7, 345);
        send(ACTION_MOVE, 11, 70, -1, 0);
        send(ACTION_UP, 11, 70, -1, 0);
        expect(Native.received.equals(List.of("7:0:-50", "7:1:-10", "7:3:-5")),
                "expected sheet cancellation, got " + Native.received);
        freshTap();
    }

    private void cancelledDrag() {
        VelocityTracker.yForTest.put(7, -400f);
        drag();
        owner(ACTION_CANCEL, 260);
        settled(40);
        freshTap();
    }

    // A mandatory list never stays off its stop, and a lost finger has no velocity to give it.
    private void settlesOnItsStop() {
        scrollFrame(false);
        expect(list.getScrollY() == 100 && canvas.frameForTest == null, "off its stop");
        freshTap();
    }

    // The first row bounds the list, not the offset at which the gesture began.
    private void fastScrollStopsAtFirstRow(float shift, boolean wheel, boolean lifted) {
        list.setScrollY(shift < 0 ? 200 : 0);
        mountList(new ArrayList<>());
        VelocityTracker.yForTest.put(7, 2000f);
        if (wheel) wheel(-40);
        else {
            owner(ACTION_DOWN, 316);
            owner(ACTION_MOVE, 260);
        }
        if (lifted) owner(ACTION_UP, 260);
        publishList(shift);
        if (wheel) wheel(500);
        else {
            if (!lifted) owner(ACTION_UP, 260);
            scrollFrame(false);
        }
        expect(list.getScrollY() == -shift && scene.getPlacements$main().shownScrollY(scene, list) == 0,
                "wrong start after " + shift);
    }

    private void wheel(float up) {
        var step = MotionEvent.obtain(1L, time, ACTION_SCROLL, 80, 300, 0);
        step.wheelForTest = up;
        expect(CanvasScrollKt.scrollByWheel(canvas, step, false), "wheel step");
    }

    // A reveal animates in the new document, without the pending correction.
    private void revealIgnoresOldStart() {
        list.setScrollY(200);
        mountList(new ArrayList<>());
        VelocityTracker.yForTest.put(7, 0f);
        owner(ACTION_DOWN, 316);
        owner(ACTION_MOVE, 260);
        owner(ACTION_UP, 260);
        publishList(-160);
        var row = new SceneNode(5);
        row.setParentId(3);
        row.setWidth(100);
        row.setHeight(32);
        row.setY(20);
        list.setChildren(new int[]{5});
        scene.getNodes().put(5, row);
        var batch = ByteBuffer.allocate(24).putInt(5).putInt(1).putInt(0).putInt(0).putInt(1).putInt(0);
        CanvasScrollKt.revealRows(canvas, batch.flip(), true, null);
        scrollFrame(true);
        expect(list.getScrollY() == 130, "the correction bounded a reveal");
        scrollFrame(false);
        expect(list.getScrollY() == 20, "the reveal missed its row");
    }

    void mountList(List<ListReport> sent) {
        var placement = scene.getPlacements$main();
        placement.attach(report -> { sent.add(report); return Unit.INSTANCE; }, node -> Unit.INSTANCE);
        publishList(0);
        sent.clear();
    }

    private void publishList(float shift) {
        var placement = scene.getPlacements$main();
        var mounts = ByteBuffer.allocate(36).putInt(0x504c5845).putInt(1)
                .putInt(3).putInt(list.getGeneration()).putInt(shift != 0 ? 7 : 0);
        if (shift != 0) mounts.putInt(1).putInt(1).putInt(11).putFloat(shift);
        placement.read(scene, mounts.flip(), new int[0]);
        placement.commit(scene);
    }

    private void expectClaimedScroll(boolean windowed, List<ListReport> sent) {
        var ends = sent.stream().filter(ListReport::getCompleted).map(ListReport::getOffset).toList();
        expect(context.edgeReleases == 4 && canvas.frameForTest == null
                && ends.equals(windowed ? List.of(40f) : List.of())
                && reports.equals(windowed ? List.of() : List.of(40f)),
                "claimed gesture must settle the drag once " + sent);
    }

    private enum FlingChange { NO_SCROLL, RENEWED, INERT, TRANSPARENT_PARENT, VISIBLE }

    private void flingWithReportInFlight(FlingChange change) {
        list.setQuietHi(30);
        VelocityTracker.yForTest.put(7, -400f);
        owner(ACTION_DOWN, 316);
        owner(ACTION_MOVE, 260);
        owner(ACTION_MOVE, 240);
        owner(ACTION_UP, 240);
        var frame = canvas.frameForTest;
        expect(frame != null && moves.equals(List.of(40f, 60f)) && reports.equals(List.of(40f)),
                "expected a fling with its second sample deferred");
        var parent = scene.getNodes().get(1);
        switch (change) {
            case NO_SCROLL -> list.setFlags(FLAG_PRESSABLE);
            case RENEWED -> list.setInputToken$main(null);
            case INERT -> list.setInert(true);
            case TRANSPARENT_PARENT -> parent.setOpacity(0);
            case VISIBLE -> parent.setOpacity(0.5f);
        }
        canvas.onSceneUpdated();
        boolean visible = change == FlingChange.VISIBLE;
        expect(canvas.frameForTest == (visible ? frame : null), "wrong fling lifetime " + change);
        list.setFlags(FLAG_SCROLLS | FLAG_PRESSABLE);
        list.setInert(false);
        parent.setOpacity(1);
        canvas.onSceneUpdated();
        frame.run();
        canvas.onScrollReportComplete(3, false, 0, 300);
        expect(reports.equals(visible ? List.of(40f, 160f) : List.of(40f)) &&
                list.getScrollY() == (visible ? 160 : 60) && canvas.frameForTest == null,
                "wrong offset after " + change);
        if (change == FlingChange.RENEWED) {
            expect(list.getQuietHi() == 30, "old reply silenced a renewed list");
            owner(ACTION_DOWN, 316);
            owner(ACTION_MOVE, 260);
            expect(reports.equals(List.of(40f, 100f)), "renewed drag did not report its first move");
            owner(ACTION_CANCEL, 260);
        }
        freshTap();
    }

    private void directGestureWithReportInFlight() {
        scene.getNodes().get(1).setGestureSpec("pan");
        registerSheet(true);
        list.setQuietHi(30);
        owner(ACTION_DOWN, 316);
        owner(ACTION_MOVE, 260);
        owner(ACTION_MOVE, 240);
        expect(moves.equals(List.of(40f, 60f)) && reports.equals(List.of(40f)), "pending second sample");
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 240, 11, 240);
        expect(context.edgeReleases == 4 && reports.equals(List.of(40f)), "claim while report is pending");
        canvas.onScrollReportComplete(3, false, 0, 300);
        expect(reports.equals(List.of(40f, 60f)), "claim lost the final offset inside the new quiet interval");
        canvas.onScrollReportComplete(3, false, 0, 300);
        send(ACTION_POINTER_UP | (1 << 8), 7, 240, 11, 240);
        owner(ACTION_UP, 240);
        expect(context.edgeReleases == 4 && canvas.frameForTest == null && reports.equals(List.of(40f, 60f)),
                "duplicate settlement after claim");
    }

    private void directGestureTakesScroll(boolean windowed) {
        scene.getNodes().get(1).setGestureSpec("pan");
        registerSheet(true);
        var sent = new ArrayList<ListReport>();
        if (windowed) mountList(sent);
        drag();
        expect(context.edgeReleases == 0 && sent.stream().noneMatch(ListReport::getCompleted), "premature rest");
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 260, 11, 260);
        expectClaimedScroll(windowed, sent);
        if (!windowed) canvas.onScrollReportComplete(3, false, 0, 300);
        send(ACTION_POINTER_UP | (1 << 8), 7, 260, 11, 260);
        owner(ACTION_UP, 260);
        expectClaimedScroll(windowed, sent);
    }

    // The video host subscribes even when no native view is linked.
    static final class StylePlayback {
        public static void main(String[] args) {
            new FadedHolesTest(new CanvasHandoffTest(false)).fadeOverlay(KIND_VIDEO, true);
            new FadedHolesTest(new CanvasHandoffTest(false)).fadeOverlay(KIND_VIDEO, false);
            contact().mirroredRows();
            new CanvasHandoffTest(false).stylePlayback();
        }
    }

    // Plain hosts load CanvasHandoffTest without the optional GrowingEditText class.
    private static final class ScaledField {
        static void run() {
            var test = new CanvasHandoffTest(false);
            var scene = test.scene;
            var canvas = test.canvas;
            var list = test.list;
            var context = test.context;
            var box = scene.getNodes().get(1);
            box.setWidth(200);
            box.setHeight(80);
            list.setX(50);
            list.setY(20);
            list.setWidth(100);
            list.setHeight(40);
            list.setChildren(new int[]{4, 5});
            var field = new SceneNode(4);
            field.setKind(KIND_FIELD);
            field.setParentId(3);
            field.setX(-10);
            field.setY(-5);
            field.setWidth(120);
            field.setHeight(50);
            var cover = new SceneNode(5);
            cover.setKind(KIND_BOX);
            cover.setParentId(3);
            cover.setFlags(FLAG_PRESSABLE);
            cover.setX(50);
            cover.setY(25);
            cover.setWidth(25);
            cover.setHeight(15);
            scene.getNodes().put(4, field);
            scene.getNodes().put(5, cover);
            scene.getEditableIds().add(4);

            var root = new FieldScrollLayout(context);
            var host = new ExactFieldHost(context, "test", root, scene, canvas, () -> true, null,
                    (i, r, g, v, s, done) -> {}, (i, r, g, v, s, done) -> {},
                    (i, r, g, focus) -> Unit.INSTANCE, () -> false);
            var edit = new GrowingEditText(context);
            root.addView(edit);
            var binding = host.new FieldBinding(4, edit, null);
            host.bindings.put(4, binding);

            var timing = new CanvasTiming(0, 1, 0, 0, 0, 0, 0);
            box.setMotion$main(new CanvasMotion(0, 0, 0, 120, 60, 3, timing, null, timing, 0, 0, 0, null, 0, 3, null));
            scene.getMotionIds$main().add(1);
            scene.setGesturesVersion(1);
            Native.style = new double[]{0, 0, 1, 0, 1, Double.NaN, 0, 0, 1};
            canvas.syncGesturesFromScene$main();
            Native.style = new double[]{60, 30, 2, 0, 1, Double.NaN, 0, 0, 2};
            android.view.Choreographer.tick();
            Native.style = null;

            // The viewport clips 10 px on each side and 5 px above and below before scaling.
            var lp = (android.widget.FrameLayout.LayoutParams) edit.getLayoutParams();
            test.expect(lp != null && lp.leftMargin == 40 && lp.topMargin == 20 && edit.getParent() == root
                    && edit.getScaleX() == 2 && edit.getScaleY() == 2, "editor missed the frame");
            test.expect(lp.gravity == (Gravity.LEFT | Gravity.TOP), "a right-to-left window mirrors the editor's place");
            var draw = new android.graphics.Canvas();
            root.drawFields(draw, 3);
            test.expect(draw.ops.stream().anyMatch(op -> op.op.equals("scale") && op.l == .5f && op.t == .5f),
                    "viewport applied scale twice");
            edit.setPositionForTest(lp.leftMargin, lp.topMargin);
            edit.setScreenLocForTest(lp.leftMargin, lp.topMargin);
            var info = android.view.accessibility.AccessibilityNodeInfo.obtain();
            var bounds = new android.graphics.Rect(40, 20, 280, 120);
            info.setBoundsInScreen(bounds);
            edit.clipAccessibilityBounds(info);
            info.getBoundsInScreen(bounds);
            test.expect(bounds.equals(new android.graphics.Rect(60, 30, 260, 110)), "unscaled accessibility clip");
            test.expect(!binding.acceptDown(MotionEvent.obtain(0, 1, ACTION_DOWN, 70, 35, 0)), "tap through cover");
            test.expect(binding.acceptDown(MotionEvent.obtain(0, 2, ACTION_DOWN, 30, 15, 0)), "visible tap rejected");
            CanvasContactTest.mirroredEditor(edit);
            android.view.Choreographer.tick();
            test.expect(host.bindings.get(4) == binding && edit.getScaleX() == 1 && edit.getScaleY() == 1,
                    "editor did not return to its original scale");

            PanelField.follows(test, edit);
        }
    }

    // Run this against an app that plays layout transitions and links no gestures.
    /** A box that the page turns as a whole, in an app that has no gesture controller. */
    static final class TurnedBox {
        public static void main(String[] args) {
            var test = new CanvasHandoffTest(false);
            var scene = test.scene;
            test.list.setHeight(100);
            test.list.setChildren(new int[]{4});
            // The box stands upright around (200, 50), too long for a recording of its own. Turned, it lies across the list.
            var box = new SceneNode(4);
            box.setParentId(3);
            box.setX(180);
            box.setY(-2950);
            box.setWidth(40);
            box.setHeight(6000);
            box.setChildren(new int[]{5});
            var mark = new SceneNode(5);
            mark.setParentId(4);
            mark.setX(10);
            mark.setY(3140);
            mark.setWidth(20);
            mark.setHeight(20);
            mark.setBgColor(0xff00ff00);
            scene.getNodes().put(4, box);
            scene.getNodes().put(5, mark);
            var turn = ByteBuffer.allocate(41).putInt(0x45585446).put((byte) 2).putInt(0).putInt(1).putInt(4);
            for (float value : new float[]{0, 0, 0, 0, 0, 90}) turn.putFloat(value);
            scene.getTransforms$main().applyTail(turn.flip(), scene);
            var draw = new android.graphics.Canvas();
            test.canvas.draw(draw);
            test.expect(shows(draw, 0xff00ff00), "the list leaves out a mark that the turn brings into it");
            var place = new FieldPlacement(true, false);
            test.expect(place.resolve(scene, mark, 0, 1f, test.canvas::gestureTransform$main), "no place");
            var at = place.around(0, 0, 20, 20);
            test.expect(Math.round(at.left) == 40 && Math.round(at.top) == 40, "the mark's own place is " + at.left + "," + at.top);
        }

        private static boolean shows(android.graphics.Canvas canvas, int color) {
            return canvas.ops.stream().anyMatch(op -> op.color == color)
                    || canvas.drawn.keySet().stream().anyMatch(node -> shows(node.recorded, color));
        }
    }

    static final class PanelField {
        public static void main(String[] args) {
            var test = new CanvasHandoffTest(false);
            var scene = test.scene;
            var field = new SceneNode(4);
            field.setKind(KIND_FIELD);
            field.setParentId(1);
            field.setX(5);
            field.setWidth(120);
            field.setHeight(50);
            scene.getNodes().get(1).setChildren(new int[]{4});
            scene.getNodes().put(4, field);
            scene.getEditableIds().add(4);
            var root = new FieldScrollLayout(test.context);
            var host = new ExactFieldHost(test.context, "test", root, scene, test.canvas, () -> true, null,
                    (i, r, g, v, s, done) -> {}, (i, r, g, v, s, done) -> {},
                    (i, r, g, focus) -> Unit.INSTANCE, () -> false);
            var edit = new GrowingEditText(test.context);
            root.addView(edit, new android.widget.FrameLayout.LayoutParams(0, 0));
            host.bindings.put(4, host.new FieldBinding(4, edit, null));
            test.canvas.layoutFrame$main();
            follows(test, edit);
        }

        /** A panel in a layout transition carries the editor with it on every frame. */
        static void follows(CanvasHandoffTest test, GrowingEditText edit) {
            var box = test.scene.getNodes().get(1);
            var rest = (android.widget.FrameLayout.LayoutParams) edit.getLayoutParams();
            var left = rest.leftMargin;
            var top = rest.topMargin;
            box.setLayoutSample$main(new double[]{box.getX() + 30, box.getY() + 10, 200, 80});
            test.canvas.layoutFrame$main();
            var moved = (android.widget.FrameLayout.LayoutParams) edit.getLayoutParams();
            test.expect(moved.leftMargin == left + 30 && moved.topMargin == top + 10,
                    "editor left behind by its panel " + moved.leftMargin + "," + moved.topMargin);
        }
    }

    private void stylePlayback() {
        var box = scene.getNodes().get(1);
        var timing = new CanvasTiming(0, 1, 0.2f, 0, 0, 0, 0);
        box.setWidth(200);
        box.setHeight(80);
        // A choice of none must seed each property for a later timed change.
        var row = ByteBuffer.allocate(80).putInt(0x4e544f4d).putInt(1).putInt(1);
        row.putInt(0).putInt(0).putInt(0).putFloat(0).putFloat(0).putFloat(1).putFloat(1);
        row.putInt(16 | 32 | 256).put(new byte[24]).putFloat(0).putFloat(0).putFloat(5);
        CanvasMotionKt.readMotion(scene, row.flip());
        scene.setGesturesVersion(1);
        canvas.syncGesturesFromScene$main();
        expect(Native.received.equals(List.of("3:-1:1.0", "0:-1:0.0", "2:-1:5.0")), "missing initial style values");
        Native.received.clear();
        box.setOpacity(0);
        box.setMotion$main(new CanvasMotion(0, 0, 0, 20, 10, 1, null, timing, timing, 50, 25, 0, timing, 375, 1, null));
        list.setKind(KIND_BOX);
        list.setFlags(0);
        list.setBgColor(0x40ff0000);
        list.setBackdrop$main(new MaterialBackdrop(10, 0xffff0000));
        var tail = ByteBuffer.allocate(41).putInt(0x45585446).put((byte) 2).putInt(0).putInt(1).putInt(1);
        tail.putFloat(20).putFloat(10).putFloat(50).putFloat(25).putFloat(0).putFloat(15);
        scene.getTransforms$main().applyTail(tail.flip(), scene);
        var video = new ArrayList<Float>();
        canvas.setVideoTransformListener$main(() -> {
            video.add(scene.getTransforms$main().dx(box) + canvas.gestureTransform$main(1).getTx());
            return Unit.INSTANCE;
        });
        Native.style = new double[]{0, 0, 1, 0, 1, Double.NaN, 0, 0, 1};
        scene.setGesturesVersion(2);
        canvas.syncGesturesFromScene$main();
        expect(Native.received.equals(List.of("3:0:0.0", "0:0:20.0", "2:0:375.0")), "missing timed targets");
        Native.received.clear();
        var draw = new android.graphics.Canvas();
        canvas.draw(draw);
        expect(!list.getInAlphaLayer$main(), "glass lost blur during the delay");

        Native.style = new double[]{10, 5, 1, 90, 0.5, Double.NaN, 25, 12.5, 1};
        android.view.Choreographer.tick();
        var sample = canvas.gestureTransform$main(1);
        expect(sample.getTx() == -60 && sample.getTy() == -15, "translation applied twice");
        expect(sample.getRotateDeg() == 90 && sample.getOpacityOverride() == 0.5f, "lost the angle or the fade");
        expect(canvas.getGestures$main().fadesFrom$main(1) == 1, "lost where the fade began");
        box.setFlags(FLAG_PRESSABLE);
        box.setOpacity(1);
        // The box is 80 wide and 200 high now, with its centre at 160, 55.
        expect(CanvasPointerKt.hitTest(canvas, 160, 140, 0, false).getPressableId() == 1
                && CanvasPointerKt.hitTest(canvas, 240, 55, 0, false).getPressableId() == 0, "a press missed the turned box");
        box.setOpacity(0);
        draw.ops.clear();
        canvas.draw(draw);
        expect(box.getRenderNode() == null && list.getInAlphaLayer$main(), "cached fade or missing glass fallback");
        expect(draw.ops.stream().anyMatch(op -> op.op.equals("saveLayerAlpha") && op.alpha == 128), "missing fade");
        expect(video.equals(List.of(60f)), "video missed the frame " + video);

        Native.style = new double[]{10, 5, 0.02, 90, 0.5, Double.NaN, 25, 12.5, 0.5};
        android.view.Choreographer.tick();
        expect(sample.getScale() == 0.02f && sample.getScaleY() == 0.5f, "a style shows other factors than it has");
        Native.style[2] = 1;
        Native.style[8] = 0;
        android.view.Choreographer.tick();
        box.setOpacity(1);
        expect(CanvasPointerKt.hitTest(canvas, 160, 55, 0, false).getPressableId() == 0, "a box without height took a press");
        box.setOpacity(0);
        video.clear();

        android.animation.ValueAnimator.enabled = false;
        Native.style = new double[]{20, 10, 1, 375, 0, Double.NaN, 50, 25, 1};
        android.view.Choreographer.tick();
        expect(Native.received.equals(List.of("3:-1:0.0", "0:-1:20.0", "2:-1:375.0")), "disabled tracks still running");
        expect(canvas.gestureTransform$main(1).getRotateDeg() == 15, "a whole turn stayed at rest");
        expect(video.equals(List.of(120f)), "video missed the endpoint");

        // The fade toward 0.2 is still at 0.6 when a fade to zero interrupts it.
        android.animation.ValueAnimator.enabled = true;
        for (float[] frame : new float[][]{{1, 1}, {0.2f, 0.6f}, {0, 0.6f}}) {
            box.setOpacity(frame[0]);
            Native.style[4] = frame[1];
            scene.setGesturesVersion(scene.getGesturesVersion() + 1);
            canvas.syncGesturesFromScene$main();
        }
        float from = canvas.getGestures$main().fadesFrom$main(1);
        expect(from == 0.6f, "fade to zero began at " + from + " instead of the visible 0.6");
    }

    // Run this subset against the canvas built without list placement.
    static final class PlainFling {
        public static void main(String[] args) {
            CanvasContactTest.plain();
            for (var change : FlingChange.values()) new CanvasHandoffTest(false).flingWithReportInFlight(change);
            new CanvasHandoffTest(false).keepsNothingForALeavingPage();
        }
    }

    /** Without routes no page leaves, so a press keeps no box for one. */
    private void keepsNothingForALeavingPage() {
        try {
            var cut = PressRipple.class.getDeclaredField("cut");
            cut.setAccessible(true);
            expect(cut.get(canvas.getRipple$main()) == null, "a press without routes keeps a box for a leaving page");
        } catch (ReflectiveOperationException e) {
            throw new AssertionError(e);
        }
    }

    private static void sliders() {
        SdkLevel.at(30, () -> SliderTestKt.testSliderTouches((scene, heard) -> {
            var context = new ScrollContext();
            context.getResources().getDisplayMetrics().density = 2f;
            var view = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                    new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                    (r, i, g) -> Unit.INSTANCE, (i, y) -> Unit.INSTANCE,
                    (r, i, g, kind, value) -> heard.invoke(kind, value), () -> Unit.INSTANCE);
            view.setSizeForTest(800, 1400);
            return view;
        }));
    }

    private static SelectionDesk desk(SceneState scene) {
        var context = new ScrollContext();
        context.getResources().getDisplayMetrics().density = 1f;
        context.getAccessibilityManagerForTest().setEnabledForTest(true);
        var board = new android.content.ClipboardManager();
        context.services.put(android.content.ClipboardManager.class, board);
        var presses = new ArrayList<Integer>();
        var reports = new ArrayList<String>();
        var view = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (r, i, g) -> Unit.INSTANCE, (i, y) -> Unit.INSTANCE,
                (r, i, g, kind, value) -> {
                    if (kind == 44) reports.add(i + " " + value);
                    else presses.add(i);
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        view.setSizeForTest(400, 700);
        view.setAttachedToWindowForTest(true);
        var events = new ArrayList<android.view.accessibility.AccessibilityEvent>();
        new android.widget.FrameLayout(context) {
            @Override public boolean onRequestSendAccessibilityEvent(android.view.View child, android.view.accessibility.AccessibilityEvent event) {
                return events.add(event);
            }
        }.addView(view);
        return new SelectionDesk(view, () -> board.copied, presses, events, reports);
    }

    private static void selections() {
        SdkLevel.at(30, () -> TextSelectionTestKt.testTextSelection(CanvasHandoffTest::desk, values -> {
            Native.style = values;
            return Unit.INSTANCE;
        }));
        for (int level : new int[]{30, 31}) {
            SdkLevel.at(level, () -> TextSelectionTestKt.testShapedSelection(CanvasHandoffTest::desk, level > 30));
        }
    }

    static void run() {
        sliders();
        selections();
        FrameDocumentTest.mount(new CanvasHandoffTest(false).canvas);
        new FrameFitTest(new CanvasHandoffTest(false)).run();
        FrameTabsTest.mount(new CanvasHandoffTest(false).canvas);
        MediaEdgesTest.run();
        new CanvasHandoffTest().sheetPress();
        var focused = new CanvasHandoffTest(false);
        focused.expect(!focused.canvas.getDefaultFocusHighlightEnabled(), "a focused canvas darkens the page");
        new CanvasHandoffTest().detachBreaksClickCount();
        MovingPanelTest.rippleHostReportsItsFrames();
        new MovingPanelTest(new CanvasHandoffTest(false)).rippleWhileItsPanelMoves();
        for (var end : MovingPanelTest.End.values()) new MovingPanelTest(new CanvasHandoffTest(false)).releasedRipple(end);
        new MovingPanelTest(new CanvasHandoffTest(false)).boundsInsideAMovingPanel();
        ScaledField.run();
        new FadedHolesTest(new CanvasHandoffTest(false)).fadeOverlay(KIND_NATIVE_VIEW, true);
        new FadedHolesTest(new CanvasHandoffTest(false)).fadeOverlay(KIND_NATIVE_VIEW, false);
        new FadedHolesTest(new CanvasHandoffTest(false)).fadeShadow();
        new FadedHolesTest(new CanvasHandoffTest(false)).stackedVideo();
        for (boolean stacked : new boolean[]{false, true}) new FadedHolesTest(new CanvasHandoffTest(false)).poster(stacked);
        FadedHolesTest.stretchedList();
        for (var change : DragChange.values()) new CanvasHandoffTest().changedDuringDrag(change);
        for (boolean cancel : new boolean[]{false, true}) {
            new CanvasHandoffTest().fadeDuringDrag(false, cancel);
            new CanvasHandoffTest().fadeDuringDrag(true, cancel);
        }
        for (var change : BeforeSlop.values()) {
            new CanvasHandoffTest().hiddenBeforeSlop(change, false);
            if (change != BeforeSlop.VISIBLE) new CanvasHandoffTest().hiddenBeforeSlop(change, true);
        }
        var pending = new CanvasHandoffTest();
        pending.registerSheet(false);
        LayoutPanTestKt.testScrollFlagBeforeSlop(pending.canvas, pending.scene);
        pending.expect(pending.presses.equals(List.of("80.0,312.0,16,1,80.0,312.0")), "lost tap or accidental press on scroll loss");
        pending.expect(pending.commits.equals(List.of(29, 37, 29, 16)), "lost layout pan " + pending.commits);
        new CanvasHandoffTest().topListRetiresBeforeSlop(false);
        new CanvasHandoffTest().topListRetiresBeforeSlop(true);
        new CanvasHandoffTest().sheetKeepsClaimAfterRetirement();
        new CanvasHandoffTest().directGestureTakesScroll(true);
        new CanvasHandoffTest().directGestureTakesScroll(false);
        for (boolean lifted : List.of(false, true)) {
            var trial = new CanvasHandoffTest();
            trial.registerSheet(false);
            LayoutPanTestKt.testScrollReportRetirement(trial.canvas, trial.list, trial.reports, lifted);
        }
        new CanvasHandoffTest().directGestureWithReportInFlight();
        new CanvasHandoffTest().swappedIndices();
        new CanvasHandoffTest().secondaryChanges();
        new CanvasHandoffTest().ownerLift();
        new CanvasHandoffTest().ownerMissing();
        new CanvasHandoffTest().missingAtUp();
        new CanvasHandoffTest().undecidedLift();
        new CanvasHandoffTest().edgeRelease();
        new CanvasHandoffTest().listRenewedBeforeFirstMove();
        new CanvasHandoffTest().rejectedNativeRestart();
        new CanvasHandoffTest().retiredListDoesNotRestartSheet();
        new CanvasHandoffTest().listRemovedBeforeSheet();
        new CanvasHandoffTest().snapAfterCancel();
        new CanvasHandoffTest().horizontalSnap();
        new CanvasHandoffTest(false).interruptedHorizontalSnap();
        new CanvasHandoffTest(false).rowSwipe();
        KneePressTest.run();
        for (var leftward : List.of(false, true)) new CanvasHandoffTest(false).openRowCloses(leftward);
        new CanvasHandoffTest(false).openRowClosesFromElsewhere();
        for (var wheel : List.of(false, true)) {
            new CanvasHandoffTest(false).writeDuringScroll(wheel);
            new CanvasHandoffTest(false).writeStopsItsOwnScroll(wheel);
        }
        new CanvasHandoffTest(false).wheelAfterSnappedDrag();
        for (var action : Interruption.values()) new CanvasHandoffTest(false).interruptedSnap(action);
        new CanvasHandoffTest().sheetOverCoveredPage();
        new CanvasHandoffTest().smoothRevealInSheet();
        new CanvasHandoffTest().sheetRemovedBeforeLift();
        new CanvasHandoffTest().sheetReplacedDuringDrag();
        new CanvasHandoffTest().interruptedAfterRemoval();
        new CanvasHandoffTest().replaceDraggingList(false);
        new CanvasHandoffTest().replaceDraggingList(true);
        new CanvasHandoffTest().sheetRemovedWithScrollWrite();
        new CanvasHandoffTest().sheetRemovedWithOtherAxisWrite();
        new CanvasHandoffTest().sheetRemovedDuringPress();
        new CanvasHandoffTest().unrelatedSyncDuringDrag();
        new CanvasHandoffTest().sheetRemovedDuringSnap();
        new CanvasHandoffTest().sheetRemovedAfterLift();
        new CanvasHandoffTest().flingAfterLift();
        new CanvasHandoffTest().hiddenPlacementFling(true);
        new CanvasHandoffTest().hiddenPlacementFling(false);
        new CanvasHandoffTest().turnWhileSceneWaits();
        for (var wheel : List.of(false, true)) {
            new CanvasHandoffTest(false).fastScrollStopsAtFirstRow(80, wheel, false);
            new CanvasHandoffTest(false).fastScrollStopsAtFirstRow(-160, wheel, false);
        }
        new CanvasHandoffTest(false).fastScrollStopsAtFirstRow(-160, false, true);
        new CanvasHandoffTest(false).revealIgnoresOldStart();
        new CanvasHandoffTest().sheetTakeover();
        new CanvasHandoffTest().cancelledOwnerSnap();
        new CanvasHandoffTest().cancelledOwnerFling();
        new CanvasHandoffTest().cancelledSecondary();
        new CanvasHandoffTest().cancelledSheetOwner();
        new CanvasHandoffTest().cancelledDrag();
        new CanvasHandoffTest().flingWithReportInFlight(FlingChange.INERT);
        VelocityTracker.yForTest.clear();
        System.out.println("CanvasHandoffTest passed");
    }
}
