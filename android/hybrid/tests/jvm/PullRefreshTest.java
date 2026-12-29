package exact.android;

import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.graphics.Insets;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import exact.android.images.ImageStore;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.PullRefreshKt.*;
import static exact.android.SceneKt.*;

// Pulls a list on the production canvas. One dp is one pixel, and the list is 400 wide and 700 high.
final class PullRefreshTest {
    private static final int REFRESH = 28;
    private static final int ACCENT = 0xff3366cc;
    /** The middle of the resting disc. */
    private static final float RESTING = 44;

    private final List<Integer> pans = new ArrayList<>();
    private final List<Integer> asked = new ArrayList<>();
    private final SceneState scene = new SceneState();
    private final SceneNode list = scroller(3, 1);
    private ExactCanvasView canvas;
    private final int slop;
    private long now = 1000;

    private PullRefreshTest() {
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 1f;
        var page = new SceneNode(1);
        page.setWidth(400);
        page.setHeight(700);
        page.setChildren(new int[]{3});
        scene.getNodes().put(1, page);
        scene.setRoots(new int[]{1});
        list.setFlags(FLAG_SCROLLS | FLAG_REFRESH);
        list.setHeight(700);
        list.setContentHeight(2000);
        list.setTextColor(ACCENT);
        canvas = canvas(context);
        slop = canvas.getTouchSlop$main();
        at(0);
    }

    private ExactCanvasView canvas(Context context) {
        var canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    if (id == 1 && (kind == 29 || kind == 16 || kind == 37)) pans.add(kind);
                    if (kind == REFRESH) asked.add(id);
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
        return canvas;
    }

    private SceneNode scroller(int id, int parent) {
        var node = new SceneNode(id);
        node.setParentId(parent);
        node.setKind(KIND_SCROLL);
        node.setFlags(FLAG_SCROLLS);
        node.setWidth(400);
        scene.getNodes().put(id, node);
        scene.getScrollableIds().add(id);
        return node;
    }

    private SceneNode inner(float height, float content) {
        var node = scroller(4, 3);
        node.setHeight(height);
        node.setContentHeight(content);
        list.setChildren(new int[]{4});
        return node;
    }

    private static void check(boolean ok, String why) {
        if (!ok) throw new AssertionError(why);
    }

    private void at(int later) {
        now += later;
        SystemClock.setUptimeMillisForTest(now);
    }

    private void send(int action, float x, float y, boolean second) {
        var event = MotionEvent.obtain(1, now, action, x, y, 0);
        if (second) event.setSecondForTest(9, 200, 300);
        check(canvas.onTouchEvent(event), "unhandled contact " + action);
        event.recycle();
    }

    private void move(float y) {
        send(ACTION_MOVE, 80, y, false);
    }

    /** Moves the finger down in two steps, by this much more than the touch slop. */
    private void pull(float by) {
        send(ACTION_DOWN, 80, 100, false);
        move(100 + slop + by / 2);
        move(100 + slop + by);
    }

    private void lift() {
        send(ACTION_UP, 80, 0, false);
    }

    private Canvas draw() {
        var draw = new Canvas() {
            @Override public boolean isHardwareAccelerated() { return false; }
        };
        canvas.draw(draw);
        return draw;
    }

    /** Checks the middle of the disc and its scale, or that there is none. */
    private void shows(String why, float middle, float scale) {
        var ops = draw().ops;
        for (int i = 2; i < ops.size(); i++) {
            if (!ops.get(i).op.equals("drawCircle")) continue;
            float y = ops.get(i - 2).t;
            float size = ops.get(i - 1).l;
            check(Math.abs(y - middle) < 0.01f && Math.abs(size - scale) < 0.01f, why + ": at " + y + ", scale " + size);
            return;
        }
        check(scale == 0, why + ": no indicator");
    }

    private void hidden(String why) {
        shows(why, 0, 0);
    }

    /** The app has answered to the last `refresh`, and shows this. */
    private void answer(boolean refreshing) {
        var settled = canvas.releaseSettlement$main(3, REFRESH);
        refreshing(refreshing);
        settled.invoke();
    }

    private void refreshing(boolean on) {
        list.setFlags(FLAG_SCROLLS | FLAG_REFRESH | (on ? FLAG_REFRESHING : 0));
        canvas.onSceneUpdated();
    }

    private void asks(int times, String why) {
        check(asked.size() == times && asked.stream().allMatch(id -> id == 3), why + ": asked " + asked);
    }

    private static void followsTheFingerAndStaysWhileTheAppRefreshes() {
        var test = new PullRefreshTest();
        test.pull(64);
        test.shows("halfway to the trigger", 12, 1);
        test.move(100 + test.slop + 256);
        test.shows("beyond the trigger the disc resists", 92, 1);
        check(test.list.getScrollY() == 0, "the rows moved");
        test.asks(0, "before the finger lifts");
        test.lift();
        test.asks(1, "after a pull beyond the trigger");
        test.at(100);
        test.shows("on its way to rest", 92 - 48 * 0.75f, 1);
        test.at(100);
        test.answer(true);
        test.shows("at rest", RESTING, 1);
        test.at(60_000);
        test.shows("while the app refreshes", RESTING, 1);
        test.pull(200);
        test.lift();
        test.asks(1, "a pull while the app refreshes");
        test.refreshing(false);
        test.at(75);
        test.shows("leaving", RESTING, 0.5f);
        test.at(75);
        test.hidden("after the refresh");
    }

    private static void leavesWhenTheAppNeverRefreshes() {
        var test = new PullRefreshTest();
        test.pull(200);
        test.lift();
        // Another update of the scene is not an answer.
        test.canvas.onSceneUpdated();
        test.at(5000);
        test.shows("before the answer", RESTING, 1);
        test.answer(false);
        test.at(150);
        test.hidden("after the answer");
        test.pull(200);
        test.lift();
        test.asks(2, "a second pull");
    }

    private static void returnsWithoutATrigger() {
        var test = new PullRefreshTest();
        test.pull(128);
        test.lift();
        test.asks(0, "a pull up to the trigger");
        test.at(100);
        test.shows("on its way back", -20 + 64 * 0.25f, 1);
        test.at(100);
        test.hidden("back");

        test.pull(200);
        test.move(100 + test.slop - 30);
        check(test.list.getScrollY() == 30, "the rest of the move up belongs to the rows " + test.list.getScrollY());
        test.lift();
        test.asks(0, "a pull that was pushed back");

        var second = new PullRefreshTest();
        second.pull(200);
        second.send(ACTION_POINTER_DOWN, 80, 300, true);
        second.send(ACTION_MOVE, 80, 400, true);
        check(second.canvas.getContext().edgePulls == 0, "the edge stretched under the returning indicator");
        second.send(ACTION_MOVE, 80, 370, true);
        check(second.list.getScrollY() == 30, "the rows no longer follow the finger");
        second.lift();
        second.asks(0, "a second finger");

        var cancelled = new PullRefreshTest();
        cancelled.pull(200);
        cancelled.send(ACTION_CANCEL, 80, 300, false);
        cancelled.asks(0, "a cancelled touch");
        cancelled.at(200);
        cancelled.hidden("after a cancelled touch");
    }

    private static void startsOnlyAtTheTop() {
        var test = new PullRefreshTest();
        test.list.setScrollY(50);
        test.pull(400);
        test.hidden("from below the top");
        test.lift();
        test.asks(0, "from below the top");

        var across = new PullRefreshTest();
        across.send(ACTION_DOWN, 80, 100, false);
        across.send(ACTION_MOVE, 280, 160, false);
        across.send(ACTION_MOVE, 280, 500, false);
        across.lift();
        across.asks(0, "a sideways drag");

        var plain = new PullRefreshTest();
        plain.list.setFlags(FLAG_SCROLLS);
        plain.pull(400);
        plain.lift();
        plain.asks(0, "without `refresh`");

        var disabled = new PullRefreshTest();
        disabled.list.setFlags(FLAG_SCROLLS | FLAG_REFRESH | FLAG_DISABLED);
        disabled.pull(400);
        disabled.lift();
        disabled.asks(0, "a disabled list");
    }

    private static void anInnerScrollerGoesFirst() {
        var test = new PullRefreshTest();
        var inner = test.inner(300, 900);
        inner.setScrollY(40);
        test.pull(300);
        test.lift();
        check(inner.getScrollY() == 0, "the inner rows stayed at " + inner.getScrollY());
        test.asks(0, "an inner scroller below its top");
        test.pull(200);
        test.lift();
        test.asks(1, "an inner scroller at its top");

        // No scroller of a short page can move, so the sideways one takes the drag.
        var rail = new PullRefreshTest();
        rail.list.setContentHeight(700);
        rail.inner(100, 100).setContentWidth(900);
        rail.pull(200);
        rail.lift();
        rail.asks(1, "over a sideways scroller of a short page");
    }

    private static void aShortListObeysTouchAction() {
        String[] actions = {"auto", "none", "pan-x", "pan-y"};
        for (int touch = 0; touch < actions.length; touch++) {
            var test = new PullRefreshTest();
            test.list.setContentHeight(20);
            test.list.setMotion$main(new CanvasMotion(0, 0, touch, 0, 0, 1, null, null, null, 0, 0, 0, null, 0, 1, null));
            test.pull(200);
            test.lift();
            test.asks(touch == 0 || touch == 3 ? 1 : 0, "a short list with touch-action " + actions[touch]);
        }
    }

    /** The list is too short to scroll, and a native view that takes every touch fills it. */
    private final class OverNativeView {
        final List<Integer> heard = new ArrayList<>();
        final ExactNativeContainer container = new ExactNativeContainer(canvas.getContext());

        OverNativeView(SceneNode parent) {
            list.setContentHeight(20);
            var node = new SceneNode(5);
            node.setKind(KIND_NATIVE_VIEW);
            node.setParentId(parent.getId());
            node.setWidth(400);
            node.setHeight(700);
            scene.getNodes().put(5, node);
            scene.setTrackNativeViews(true);
            parent.setChildren(new int[]{5});
            var route = new NativeHandoff(scene, canvas, 5);
            container.setHandoff(route);
            container.setForwardTouchToCanvas(route::forward);
            container.setSizeForTest(400, 700);
            container.addView(new View(canvas.getContext()) {
                @Override public boolean onTouchEvent(MotionEvent event) {
                    heard.add(event.getActionMasked());
                    return true;
                }
            });
        }

        void send(int action, float y) {
            var event = MotionEvent.obtain(1, now, action, 80, y, 0);
            container.dispatchTouchEvent(event);
            event.recycle();
        }

        /** Drags by this much in two steps. Returns whether the view kept the whole drag. */
        boolean keeps(float by, Runnable beforeSlop) {
            heard.clear();
            send(ACTION_DOWN, 300);
            beforeSlop.run();
            send(ACTION_MOVE, 300 + by / 2);
            send(ACTION_MOVE, 300 + by);
            send(ACTION_UP, 300 + by);
            return heard.equals(List.of(ACTION_DOWN, ACTION_MOVE, ACTION_MOVE, ACTION_UP));
        }

        boolean keeps(float by) {
            return keeps(by, () -> {});
        }
    }

    private static void aNativeViewInAShortListGivesUpOnlyAPull() {
        var test = new PullRefreshTest();
        var view = test.new OverNativeView(test.list);
        check(view.keeps(-300), "the list took a drag up");
        test.asks(0, "a drag up");
        check(!view.keeps(300), "the view kept a pull");
        test.asks(1, "a pull from a native view");
        check(view.keeps(300), "the list took a pull before the app answered");
        test.answer(true);
        check(view.keeps(300), "the list took a pull while the app refreshes");
        test.asks(1, "pulls before the refresh ended");
        test.refreshing(false);
        test.list.setFlags(FLAG_SCROLLS | FLAG_REFRESH | FLAG_DISABLED);
        check(view.keeps(300), "a disabled list took a pull");
        test.list.setFlags(FLAG_SCROLLS);
        check(view.keeps(300), "a list without `refresh` took a pull");
        test.asks(1, "a list that cannot be pulled");

        // The same finger can pull once the refresh ends, as it can from the canvas.
        for (boolean fromView : new boolean[]{false, true}) {
            var ended = new PullRefreshTest();
            ended.list.setContentHeight(20);
            ended.refreshing(true);
            if (fromView) {
                var over = ended.new OverNativeView(ended.list);
                check(!over.keeps(300, () -> ended.refreshing(false)), "the view kept a pull after the refresh");
            } else {
                ended.send(ACTION_DOWN, 80, 100, false);
                ended.refreshing(false);
                ended.move(250);
                ended.move(400);
                ended.lift();
            }
            ended.asks(1, "a refresh that ended under the finger, from a view: " + fromView);
        }

        // The nearest scroller with `refresh` answers for those around it.
        var nested = new PullRefreshTest();
        var inner = nested.inner(700, 20);
        inner.setFlags(FLAG_SCROLLS | FLAG_REFRESH | FLAG_REFRESHING);
        check(nested.new OverNativeView(inner).keeps(300), "an outer list took a pull from a busy inner one");
        nested.asks(0, "a busy inner list");
    }

    private static void showsWhatTheAppStarts() {
        var test = new PullRefreshTest();
        test.refreshing(true);
        test.at(200);
        test.shows("growing", RESTING, 0.5f);
        test.at(200);
        test.shows("grown", RESTING, 1);
        test.asks(0, "a refresh of the app");
        // The scroller of another mount has its own indicator.
        test.list.setGeneration(2);
        test.refreshing(false);
        test.hidden("a replaced scroller");
    }

    private static void drawsTheRing() {
        var test = new PullRefreshTest();
        test.pull(128);
        test.ring("a full arc below the trigger is faint", 27, 288, 0x4c, true);
        test.move(100 + test.slop + 130);
        test.at(300);
        test.ring("beyond the trigger", 29.8f, 288, 0xff, true);
        check(!test.asksForAFrame(), "a finger that rests asks for frames");
        test.lift();
        test.at(200 + 666);
        test.ring("the arc of the pull has closed", 284.4f, 3.6f, 0xff, false);
        test.at(666);
        test.ring("half a cycle later", 66.6f, 288, 0xff, false);
        ValueAnimator.enabled = false;
        test.ring("without animations", 0, 288, 0xff, false);
        check(!test.asksForAFrame(), "a still indicator asks for frames");
        ValueAnimator.enabled = true;
        check(test.asksForAFrame(), "a moving indicator asks for no frame");
    }

    private boolean asksForAFrame() {
        int frames = canvas.invalidateCount;
        draw();
        return canvas.invalidateCount > frames;
    }

    private void ring(String why, float start, float sweep, int alpha, boolean arrow) {
        var ops = draw().ops;
        var arc = ops.stream().filter(op -> op.op.equals("drawArc")).findFirst().orElseThrow();
        check(Math.abs(arc.l - start) < 1 && Math.abs(arc.t - sweep) < 1, why + ": from " + arc.l + " by " + arc.t);
        check(arc.color == ((ACCENT & 0xffffff) | alpha << 24), why + ": " + Integer.toHexString(arc.color));
        check(ops.stream().anyMatch(op -> op.op.equals("drawPath")) == arrow, why + ": arrow");
    }

    private static void restsBelowTheStatusBar() {
        var test = new PullRefreshTest();
        test.canvas.rootInsetsForTest = new WindowInsets(Insets.of(0, 30, 0, 0));
        test.list.setY(10);
        test.pull(200);
        test.lift();
        test.at(200);
        test.shows("below the bar", RESTING + 20, 1);
    }

    private static void theFirstSceneCanComeBeforeTheInsets() {
        var test = new PullRefreshTest();
        test.refreshing(true);
        test.canvas.rootInsetsForTest = new WindowInsets(Insets.of(0, 30, 0, 0));
        test.at(400);
        test.shows("insets after the first scene", RESTING + 30, 1);
    }

    /** The page and a sheet share the scene, and the page hears of an update first. */
    private static void restsBelowTheStatusBarInASheet() {
        var sheet = new PullRefreshTest();
        sheet.scene.getNodes().get(1).setFlags(FLAG_DIALOG_ROOT);
        sheet.canvas.rootInsetsForTest = new WindowInsets(Insets.of(0, 30, 0, 0));
        sheet.refreshing(true);
        var own = sheet.canvas(sheet.canvas.getContext());
        own.setRenderRootOverride(1);
        own.rootInsetsForTest = sheet.canvas.rootInsetsForTest;
        own.onSceneUpdated();
        sheet.canvas = own;
        sheet.at(400);
        sheet.shows("in a sheet", RESTING + 30, 1);
    }

    private static void answersToAnAccessibilityAction() {
        var test = new PullRefreshTest();
        var provider = test.canvas.getAccessibilityNodeProvider();
        var action = test.action();
        check(action != 0, "no action");
        check(provider.performAction(3, action, null), "the action failed");
        test.asks(1, "the action");
        check(test.action() == 0 && !provider.performAction(3, action, null), "an action before the answer");
        test.answer(true);
        check(test.action() == 0, "an action while the app refreshes");
        test.at(400);
        test.shows("after the action", RESTING, 1);
        test.refreshing(false);
        check(test.action() == action, "no action after the refresh");
        test.list.setFlags(FLAG_SCROLLS | FLAG_REFRESH | FLAG_DISABLED);
        check(test.action() == 0 && !provider.performAction(3, action, null), "the action of a disabled list");
    }

    private int action() {
        return canvas.getAccessibilityNodeProvider().createAccessibilityNodeInfo(3).getActionList().stream()
                .filter(action -> "Refresh".contentEquals(action.getLabel() == null ? "" : action.getLabel()))
                .mapToInt(action -> action.getId()).findFirst().orElse(0);
    }

    private static void aPullInsideAPanHasOneOwner() {
        var test = new PullRefreshTest();
        test.scene.getNodes().get(1).setMotion$main(
                new CanvasMotion(0, 0, 28, 0, 0, 1, null, null, null, 0, 0, 0, null, 0, 1, null));
        test.pull(200);
        test.send(ACTION_CANCEL, 80, 300, false);
        test.asks(0, "cancelled pull inside a pan");
        check(test.pans.isEmpty(), "the pan took a cancelled pull");
        test.at(300);
        test.pull(200);
        test.lift();
        test.asks(1, "fresh pull after cancellation");
        check(test.pans.isEmpty(), "the pan shared the pull");
        test.answer(false);
        test.list.setFlags(FLAG_SCROLLS);
        test.pull(200);
        test.send(ACTION_CANCEL, 80, 300, false);
        test.asks(1, "refresh disabled");
        check(test.pans.equals(List.of(29, 29, 37)), "expected two moves and a cancel: " + test.pans);
    }

    static void run() {
        aPullInsideAPanHasOneOwner();
        followsTheFingerAndStaysWhileTheAppRefreshes();
        leavesWhenTheAppNeverRefreshes();
        returnsWithoutATrigger();
        startsOnlyAtTheTop();
        anInnerScrollerGoesFirst();
        aShortListObeysTouchAction();
        aNativeViewInAShortListGivesUpOnlyAPull();
        showsWhatTheAppStarts();
        drawsTheRing();
        answersToAnAccessibilityAction();
        SdkLevel.at(30, PullRefreshTest::restsBelowTheStatusBar);
        SdkLevel.at(30, PullRefreshTest::theFirstSceneCanComeBeforeTheInsets);
        SdkLevel.at(30, PullRefreshTest::restsBelowTheStatusBarInASheet);
        SystemClock.setUptimeMillisForTest(1000);
        System.out.println("PullRefreshTest passed");
    }
}
