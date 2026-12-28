package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.view.MotionEvent;
import android.view.VelocityTracker;
import android.view.accessibility.AccessibilityNodeInfo;
import android.widget.OverScroller;
import exact.android.images.ImageStore;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

abstract class CanvasDragTest {
    static final class ScrollContext extends Context implements OverScroller.Frames {
        boolean halfway;
        public boolean halfway() { return halfway; }
    }

    final ScrollContext context = new ScrollContext();
    final SceneState scene = new SceneState();
    final SceneNode list = new SceneNode(3);
    final ExactCanvasView canvas;
    final List<Float> reports = new ArrayList<>();
    final List<Float> moves = new ArrayList<>();
    final List<Integer> commits = new ArrayList<>();
    final List<String> rests = new ArrayList<>();
    final List<String> presses = new ArrayList<>();
    /** What each element said, with its id. */
    final List<String> said = new ArrayList<>();
    long time;

    CanvasDragTest(boolean sheetGesture) {
        context.getResources().getDisplayMetrics().density = 1f;
        var sheet = new SceneNode(1);
        sheet.setWidth(400);
        sheet.setHeight(700);
        sheet.setChildren(new int[]{3});
        if (sheetGesture) sheet.setGestureSpec("pan scroll=handoff");
        list.setParentId(1);
        list.setKind(KIND_SCROLL);
        list.setFlags(FLAG_SCROLLS | FLAG_PRESSABLE);
        list.setWidth(400);
        list.setHeight(700);
        list.setContentHeight(1000);
        list.setQuietLo(0);
        list.setQuietHi(300);
        scene.getNodes().put(1, sheet);
        scene.getNodes().put(3, list);
        scene.setRoots(new int[]{1});
        if (sheetGesture) scene.getGestureNodeIds().add(1);
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> { presses.add(""); return Unit.INSTANCE; },
                (id, y) -> { reports.add(y); return Unit.INSTANCE; },
                (rev, id, gen, kind, value) -> {
                    if (kind == 0) presses.add(value);
                    else commits.add(kind);
                    if (kind == 255) rests.add(value);
                    if (kind == 0) said.add("press " + id);
                    if (kind == 255) said.add(id + ":" + value);
                    return Unit.INSTANCE;
                },
                () -> { moves.add(list.getReportOffset()); return Unit.INSTANCE; });
        canvas.setSizeForTest(400, 700);
        canvas.syncGesturesFromScene$main();
        Native.received.clear();
        VelocityTracker.yForTest.clear();
        VelocityTracker.yForTest.put(11, -1000f);
    }

    void send(int action, int id, int y, int other, int otherY) {
        sendAt(action, id, 80, y, other, 80, otherY, 0);
    }

    void cancelPointer(int index, int id, int y, int other, int otherY) {
        sendAt(ACTION_POINTER_UP | (index << 8), id, 80, y, other, 80, otherY, FLAG_CANCELED);
    }

    void sendAt(int action, int id, int x, int y, int other, int otherX, int otherY, int flags) {
        time += 20;
        var event = MotionEvent.obtain(1L, time, action, x, y, 0);
        event.setFlagsForTest(flags);
        event.setPointerIdForTest(id);
        event.setSecondForTest(other, otherX, otherY);
        if (!canvas.onTouchEvent(event)) throw new AssertionError("unhandled contact " + action);
        if (event.liveCopies != 0) throw new AssertionError("retained sample");
        event.recycle();
    }

    void owner(int action, int y) {
        send(action, 7, y, -1, 0);
    }

    void expect(boolean ok, String message) {
        if (!ok) throw new AssertionError(message + " scroll " + list.getScrollX() + "," + list.getScrollY()
                + " moves " + moves + " reports " + reports + " edges " + context.edgeReleases);
    }

    void drag() {
        // The first 16 px clear touch slop. The remaining 40 scroll the list.
        owner(ACTION_DOWN, 316);
        owner(ACTION_MOVE, 260);
        expect(moves.equals(List.of(40f)) && reports.isEmpty(), "quiet drag");
    }

    void freshTap() {
        expect(presses.isEmpty(), "contact leaked a press");
        owner(ACTION_DOWN, 300);
        owner(ACTION_UP, 300);
        expect(presses.size() == 1, "next tap");
    }

    void sheetPress() {
        presentSheetOverCoveredPage();
        var viewport = new android.view.View(context);
        viewport.setScreenLocForTest(7, 9);
        canvas.setPressViewport$main(viewport);
        canvas.setScreenLocForTest(47, 109);
        list.setX(12);
        list.setY(56);
        freshTap();
        owner(ACTION_DOWN, 300);
        list.setParentId(4);
        owner(ACTION_UP, 300);
        expect(presses.equals(List.of("120.0,400.0,16,1,68.0,244.0", "120.0,400.0,16,2")),
                "sheet and reparented press samples " + presses);
    }

    void detachBreaksClickCount() {
        list.setX(12);
        list.setY(56);
        freshTap();
        owner(ACTION_DOWN, 300);
        owner(ACTION_UP, 300);
        canvas.detachForTest();
        owner(ACTION_DOWN, 300);
        owner(ACTION_UP, 300);
        var ax = canvas.getAccessibilityNodeProvider();
        expect(ax.performAction(3, AccessibilityNodeInfo.ACTION_CLICK, null), "accessible press");
        owner(ACTION_DOWN, 300);
        var up = MotionEvent.obtain(1, time += 20, ACTION_UP, 82, 302,
                android.view.KeyEvent.META_SHIFT_ON | android.view.KeyEvent.META_ALT_ON);
        up.setPointerIdForTest(7);
        expect(canvas.onTouchEvent(up), "modified release");
        up.recycle();
        // An empty payload follows the ordinary press path, which supplies the zero record.
        String first = "80.0,300.0,16,1,68.0,244.0";
        expect(presses.equals(List.of(first, "80.0,300.0,16,2,68.0,244.0", first, "",
                "82.0,302.0,21,1,70.0,246.0")), "press samples " + presses);
    }

    void settled(float at) {
        expect(reports.equals(List.of(at)) && list.getReportOffset() == at
                && context.edgeReleases == 4 && canvas.frameForTest == null, "settled once at " + at);
        canvas.onScrollReportComplete(3, false, 0, 300);
    }

    void swappedIndices() {
        owner(ACTION_DOWN, 316);
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 316, 11, 200);
        send(ACTION_MOVE, 11, 100, 7, 316);
        expect(moves.isEmpty(), "stationary owner");
        send(ACTION_MOVE, 11, 100, 7, 260);
        send(ACTION_MOVE, 7, 250, 11, 120);
        expect(moves.equals(List.of(40f, 50f)), "owner deltas");
        send(ACTION_POINTER_UP | (1 << 8), 7, 250, 11, 120);
        owner(ACTION_UP, 250);
        settled(50);
    }

    void secondaryChanges() {
        drag();
        send(ACTION_POINTER_DOWN, 11, 100, 7, 260);
        send(ACTION_MOVE, 11, 90, 7, 293);
        send(ACTION_POINTER_UP, 11, 90, 7, 293);
        owner(ACTION_MOVE, 296);
        expect(moves.equals(List.of(40f, 7f, 4f)) && reports.isEmpty()
                && context.edgeReleases == 0, "drag survives second finger");
        owner(ACTION_UP, 296);
        settled(4);
    }

    void retire() {
        drag();
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 260, 11, 200);
        send(ACTION_POINTER_UP | (1 << 8), 11, 100, 7, 260);
    }

    void ownerLift() {
        retire();
        settled(40);
        send(ACTION_MOVE, 11, 500, -1, 0);
        send(ACTION_UP, 11, 300, -1, 0);
        settled(40);
        freshTap();
    }

    void ownerMissing() {
        drag();
        VelocityTracker.yForTest.put(7, -400f);
        send(ACTION_MOVE, 11, 100, -1, 0);
        settled(40);
        send(ACTION_CANCEL, 11, 100, -1, 0);
        settled(40);
        freshTap();
    }

    void missingAtUp() {
        drag();
        VelocityTracker.yForTest.put(7, -400f);
        send(ACTION_UP, 11, 300, -1, 0);
        settled(40);
        freshTap();
    }

    void undecidedLift() {
        owner(ACTION_DOWN, 300);
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 300, 11, 300);
        send(ACTION_POINTER_UP, 7, 300, 11, 300);
        send(ACTION_UP, 11, 300, -1, 0);
        freshTap();
    }

    private void pullBottom() {
        owner(ACTION_DOWN, 516);
        owner(ACTION_MOVE, 200);
        owner(ACTION_MOVE, 180);
        expect(context.edgePulls == 1, "bottom pull");
    }

    void listRemovedBeforeSheet() {
        pullBottom();
        scene.getNodes().remove(3);
        canvas.onSceneUpdated();
        expect(context.edgeReleases == 4 && reports.isEmpty(), "release lost scroll owner");
        registerSheet(false);
        owner(ACTION_UP, 180);
        expect(context.edgeReleases == 4 && reports.isEmpty(), "skip obsolete offset");
    }

    enum DragChange { FADE, NO_HEIGHT, NO_WIDTH, OTHER_DIALOG, DETACHED }

    void changedDuringDrag(DragChange change) {
        registerSheet(false);
        VelocityTracker.yForTest.put(7, -400f);
        drag();
        var parent = scene.getNodes().get(1);
        switch (change) {
            case FADE -> parent.setOpacity(0);
            case NO_HEIGHT -> list.setHeight(0);
            case NO_WIDTH -> list.setWidth(0);
            case OTHER_DIALOG -> parent.setFlags(FLAG_DIALOG_ROOT);
            case DETACHED -> scene.setRoots(new int[0]);
        }
        canvas.onSceneUpdated();
        owner(ACTION_MOVE, 240);
        expect(moves.equals(change == DragChange.FADE ? List.of(40f, 60f) : List.of(40f)),
                "wrong capture after " + change);
        owner(ACTION_UP, 240);
        expect(canvas.frameForTest == null, "invisible list coasted after " + change);
        if (change == DragChange.FADE) {
            expect(reports.equals(List.of(60f)), "lost final offset through fade " + reports);
            canvas.onScrollReportComplete(3, false, 0, 300);
        } else expect(reports.isEmpty(), "retired list reported after " + change);
        parent.setFlags(0);
        parent.setOpacity(1);
        list.setWidth(400);
        list.setHeight(700);
        scene.setRoots(new int[]{1});
        canvas.onSceneUpdated();
        freshTap();
    }

    void fadeDuringDrag(boolean pending, boolean cancel) {
        registerSheet(false);
        if (pending) list.setQuietHi(30);
        owner(ACTION_DOWN, 316);
        owner(ACTION_MOVE, 260);
        list.setOpacity(0);
        canvas.syncGesturesFromScene$main();
        canvas.applyAuthoredScroll$main();
        canvas.onSceneUpdated();
        if (pending) owner(ACTION_MOVE, 240);
        owner(cancel ? ACTION_CANCEL : ACTION_UP, 240);
        expect(canvas.frameForTest == null && reports.equals(List.of(40f)), "lost last visible move " + reports);
        canvas.onSceneUpdated();
        canvas.onScrollReportComplete(3, false, 0, 300);
        expect(reports.equals(pending ? List.of(40f, 60f) : List.of(40f)), "lost queued offset on fade " + reports);
        if (pending) canvas.onScrollReportComplete(3, false, 0, 300);
        list.setOpacity(1);
        canvas.onSceneUpdated();
        freshTap();
        expect(reports.size() == (pending ? 2 : 1), "replayed the same offset after fade");
    }

    void hiddenBeforeSlop(BeforeSlop change, boolean sheet) {
        if (sheet) canvas.gestureTransform$main(1).setTy(50);
        else registerSheet(false);
        owner(ACTION_DOWN, 316);
        owner(ACTION_MOVE, 312);
        change.interrupt(canvas, list, scene.getNodes().get(1));
        owner(ACTION_MOVE, 260);
        owner(ACTION_UP, 260);
        if (change == BeforeSlop.VISIBLE) {
            expect(list.getScrollY() == 40 && moves.equals(List.of(40f)) && reports.equals(List.of(40f)),
                    "partial opacity cancelled a visible list");
            return;
        }
        expect(list.getScrollY() == 0 && moves.isEmpty() && reports.isEmpty(),
                "a hidden list resumed the old finger before slop " + change);
        if (sheet) expect(Native.received.equals(List.of("7:0:-34", "7:1:-38", "7:1:-90", "7:2:-90")),
                "the sheet lost its contact " + Native.received);
        freshTap();
        drag();
        owner(ACTION_UP, 260);
    }

    void topListRetiresBeforeSlop(boolean remove) {
        owner(ACTION_DOWN, 300);
        expect(Native.received.equals(List.of("7:0:-50")), "missing undecided sheet contact");
        if (remove) scene.getNodes().remove(3);
        else list.setInputToken$main(null);
        canvas.onSceneUpdated();
        var retired = List.copyOf(Native.received);
        owner(ACTION_MOVE, 250);
        owner(ACTION_MOVE, 370);
        owner(ACTION_UP, 370);
        expect(Native.received.equals(retired), "retired list restarted the sheet " + Native.received);
        expect(retired.size() == 2 && retired.get(1).startsWith("7:3:"), "expected one cancellation " + retired);
        expect(moves.isEmpty() && reports.isEmpty(), "obsolete list scrolled");
        if (remove) scene.getNodes().put(3, list);
        freshTap();
    }

    void sheetKeepsClaimAfterRetirement() {
        owner(ACTION_DOWN, 300);
        owner(ACTION_MOVE, 340);
        list.setInputToken$main(null);
        canvas.onSceneUpdated();
        owner(ACTION_MOVE, 365);
        owner(ACTION_UP, 365);
        expect(Native.received.equals(List.of("7:0:-50", "7:1:-10", "7:1:15", "7:2:15")),
                "list renewal cancelled the claimed sheet " + Native.received);
        freshTap();
    }

    void listRenewedBeforeFirstMove() {
        list.setScrollY(80);
        owner(ACTION_DOWN, 316);
        var sent = List.copyOf(Native.received);
        list.setInputToken$main(null);
        list.setScrollY(0);
        canvas.onSceneUpdated();
        owner(ACTION_MOVE, 430);
        owner(ACTION_UP, 430);
        expect(Native.received.equals(sent), "renewal before slop started a sheet drag");
        expect(moves.isEmpty() && reports.isEmpty(), "renewal reported a drag before slop");
        freshTap();
    }

    void rejectedNativeRestart() {
        registerSheet(false);
        scene.setTrackNativeViews(true);
        var child = new SceneNode(4);
        child.setParentId(3);
        child.setKind(KIND_NATIVE_VIEW);
        child.setWidth(400);
        child.setHeight(700);
        scene.getNodes().put(4, child);
        list.setChildren(new int[]{4});
        var down = MotionEvent.obtain(1, 1, ACTION_DOWN, 80, 316, 0);
        var move = MotionEvent.obtain(1, 21, ACTION_MOVE, 80, 260, 0);
        try {
            expect(canvas.dispatchNativeViewHandoffTouch$main(4, down), "first native contact");
            expect(canvas.dispatchNativeViewHandoffTouch$main(4, move), "first native move");
            expect(moves.equals(List.of(40f)) && reports.isEmpty(), "missing quiet native drag");
            child.setY(400);
            expect(!canvas.dispatchNativeViewHandoffTouch$main(4, down), "moved child accepted restart");
        } finally {
            move.recycle();
            down.recycle();
        }
        settled(40);
        freshTap();
    }

    void retiredListDoesNotRestartSheet() {
        pullBottom();
        var sent = List.copyOf(Native.received);
        // A renewed list can keep its numeric id and generation.
        list.setInputToken$main(null);
        list.setScrollY(0);
        canvas.onSceneUpdated();
        owner(ACTION_MOVE, 220);
        owner(ACTION_CANCEL, 220);
        expect(Native.received.equals(sent), "retired contact restarted sheet");
        expect(context.edgeReleases == 4 && reports.isEmpty(), "retired drag settled twice");
        freshTap();
    }

    void edgeRelease() {
        pullBottom();
        send(ACTION_POINTER_DOWN | (1 << 8), 7, 180, 11, 200);
        send(ACTION_POINTER_UP, 7, 180, 11, 100);
        settled(300);
        send(ACTION_CANCEL, 11, 100, -1, 0);
        settled(300);
        freshTap();
    }

    // One mandatory destination at 100 on the observed axis.
    SceneNode presentSheetOverCoveredPage() {
        registerSheet(false);
        var page = new SceneNode(4);
        page.setFlags(FLAG_COVERED);
        page.setChildren(new int[]{1});
        scene.getNodes().put(4, page);
        scene.setRoots(new int[]{4});
        var sheet = scene.getNodes().get(1);
        sheet.setParentId(4);
        sheet.setFlags(FLAG_DIALOG_ROOT);
        canvas.setRenderRootOverride(1);
        return sheet;
    }

    void registerSheet(boolean present) {
        if (present) scene.getGestureNodeIds().add(1);
        else scene.getGestureNodeIds().clear();
        scene.setGesturesVersion(scene.getGesturesVersion() + 1);
        canvas.syncGesturesFromScene$main();
    }
}
