package exact.android;

import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Insets;
import android.view.MotionEvent;
import android.view.VelocityTracker;
import android.view.WindowInsets;
import android.view.WindowInsetsAnimationControlListener;
import android.view.WindowInsetsAnimationController;
import android.view.WindowInsetsController;
import android.view.inputmethod.InputMethodManager;
import exact.android.images.ImageStore;
import java.lang.reflect.Proxy;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

// Drags a scroller on the production canvas, above a keyboard 300 px high in a window of 700.
final class KeyboardDismissalTest {
    private static final int KEYBOARD = 300;

    private final InputMethodManager manager = new InputMethodManager();
    private final List<String> moves = new ArrayList<>();
    private final SceneNode list = scroller(3, 1);
    private final SceneState scene = new SceneState();
    private final ExactCanvasView canvas;
    private WindowInsetsAnimationControlListener asked;
    private long time;

    private KeyboardDismissalTest(int mode) {
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 1f;
        context.services.put(InputMethodManager.class, manager);
        var page = new SceneNode(1);
        page.setWidth(400);
        page.setHeight(700);
        page.setChildren(new int[]{3});
        list.setFlags(FLAG_SCROLLS | mode);
        list.setHeight(700);
        list.setContentHeight(2000);
        list.setChildren(new int[]{4});
        var rail = scroller(4, 3);
        rail.setHeight(100);
        rail.setContentWidth(900);
        rail.scrollFlags = 2;
        for (var node : List.of(page, list, rail)) scene.getNodes().put(node.getId(), node);
        scene.setRoots(new int[]{1});
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
        canvas.rootInsetsForTest = new WindowInsets(Insets.of(0, 0, 0, KEYBOARD));
        canvas.insetsControllerForTest = answer(WindowInsetsController.class, (name, args) -> {
            if (name.equals("controlWindowInsetsAnimation")) asked = (WindowInsetsAnimationControlListener) args[4];
            return null;
        });
        VelocityTracker.yForTest.clear();
    }

    private static SceneNode scroller(int id, int parent) {
        var node = new SceneNode(id);
        node.setParentId(parent);
        node.setKind(KIND_SCROLL);
        node.setFlags(FLAG_SCROLLS);
        node.setWidth(400);
        return node;
    }

    private interface Answer { Object to(String name, Object[] args); }

    private static <T> T answer(Class<T> type, Answer answer) {
        return type.cast(Proxy.newProxyInstance(KeyboardDismissalTest.class.getClassLoader(), new Class<?>[]{type},
                (proxy, method, args) -> answer.to(method.getName(), args)));
    }

    private void ready() {
        ready(KEYBOARD);
    }

    private void ready(int shown) {
        asked.onReady(answer(WindowInsetsAnimationController.class, (name, args) -> switch (name) {
            case "getShownStateInsets" -> Insets.of(0, 0, 0, shown);
            case "getHiddenStateInsets" -> Insets.of(0, 0, 0, 0);
            case "setInsetsAndAlpha" -> moves.add(((Insets) args[0]).bottom + " at " + args[2]) ? null : null;
            case "finish" -> moves.add((boolean) args[0] ? "stays" : "gone") ? null : null;
            default -> throw new AssertionError(name);
        }), 8);
    }

    private void layOut(int keyboard, Object animation, int height, float offset) {
        GeometryProjectionTestKt.layOutForKeyboard(scene, keyboard, animation, () -> {
            list.setHeight(height);
            list.setScrollY(offset);
        });
    }

    private void send(int action, int x, int y) {
        var event = MotionEvent.obtain(1L, time += 20, action, x, y, 0);
        event.setPointerIdForTest(7);
        if (!canvas.onTouchEvent(event)) throw new AssertionError("unhandled contact " + action);
        event.recycle();
    }

    private void drag(int... ys) {
        send(ACTION_DOWN, 80, ys[0]);
        for (int i = 1; i < ys.length; i++) send(ACTION_MOVE, 80, ys[i]);
    }

    private void lift(int y, float velocity) {
        VelocityTracker.yForTest.put(7, velocity);
        send(ACTION_UP, 80, y);
    }

    private void expect(int hides, String... expected) {
        if (manager.hides != hides || !moves.equals(List.of(expected))) {
            throw new AssertionError("hides " + manager.hides + ", moves " + moves + ", expected " + hides + ", "
                    + List.of(expected));
        }
    }

    private static void hidesOnceAsTheDragStarts(int mode) {
        var test = new KeyboardDismissalTest(mode);
        test.drag(316, 312);
        test.expect(0);
        test.send(ACTION_MOVE, 80, 260);
        test.expect(1);
        test.send(ACTION_MOVE, 80, 200);
        test.lift(200, -1200);
        if (test.canvas.frameForTest == null) throw new AssertionError("no fling");
        test.canvas.frameForTest.run();
        test.expect(1);
        if (test.asked != null) throw new AssertionError("a moving keyboard before Android 11");
    }

    private static void follows() {
        var test = new KeyboardDismissalTest(FLAG_KEYBOARD_FOLLOWS);
        test.list.setScrollY(1000);
        test.drag(200, 300, 390);
        if (test.asked != null) throw new AssertionError("the finger is above the keyboard");
        test.send(ACTION_MOVE, 80, 430);
        test.ready();
        test.send(ACTION_MOVE, 80, 580);
        test.send(ACTION_MOVE, 80, 350);
        test.send(ACTION_MOVE, 80, 520);
        test.expect(0, "270 at 0.100000024", "120 at 0.6", "300 at 0.0", "180 at 0.39999998");
        if (test.list.getScrollY() != 696) throw new AssertionError("the rows left the finger " + test.list.getScrollY());
        test.moves.clear();
        test.lift(520, 0);
        ValueAnimator.started.finishForTest();
        test.expect(0, "300 at 0.0", "stays");
    }

    private static void pageIsLaidOutOnce() {
        var test = new KeyboardDismissalTest(FLAG_KEYBOARD_FOLLOWS);
        test.layOut(KEYBOARD, null, 400, 1600);
        test.drag(200, 390, 430);
        test.ready();
        test.layOut(0, test, 700, 1300);
        test.send(ACTION_MOVE, 80, 480);
        // Only the rows shown moved: the page without the keyboard already ends here.
        if (test.list.getScrollY() != 1300) throw new AssertionError("moved twice " + test.list.getScrollY());
        test.lift(480, 900);
    }

    private static void settles(int y, float velocity, String... expected) {
        var test = new KeyboardDismissalTest(FLAG_KEYBOARD_FOLLOWS);
        test.list.setScrollY(1000);
        test.drag(200, y);
        // The platform can hand over the keyboard after the finger lifted.
        test.lift(y, velocity);
        test.ready();
        test.moves.clear();
        ValueAnimator.started.finishForTest();
        test.expect(0, expected);
        test.drag(200, 250);
        test.expect(0, expected);
    }

    static void run() {
        hidesOnceAsTheDragStarts(FLAG_KEYBOARD_ON_DRAG);
        hidesOnceAsTheDragStarts(FLAG_KEYBOARD_FOLLOWS);

        var across = new KeyboardDismissalTest(FLAG_KEYBOARD_ON_DRAG);
        across.send(ACTION_DOWN, 300, 50);
        across.send(ACTION_MOVE, 200, 50);
        across.send(ACTION_UP, 200, 50);
        across.expect(0);
        var fits = new KeyboardDismissalTest(FLAG_KEYBOARD_ON_DRAG);
        fits.list.setContentHeight(700);
        fits.drag(316, 200);
        fits.expect(1);
        var plain = new KeyboardDismissalTest(0);
        plain.drag(316, 200);
        plain.expect(0);

        SdkLevel.at(30, () -> {
            follows();
            pageIsLaidOutOnce();
            settles(620, 0, "0 at 1.0", "gone");
            settles(420, 900, "0 at 1.0", "gone");
            settles(620, -900, "300 at 0.0", "stays");
            var next = new KeyboardDismissalTest(FLAG_KEYBOARD_FOLLOWS);
            next.list.setScrollY(1000);
            next.drag(200, 550);
            next.ready();
            next.lift(550, 900);
            next.moves.clear();
            next.drag(200, 250);
            next.expect(0, "0 at 1.0", "gone");
            var floating = new KeyboardDismissalTest(FLAG_KEYBOARD_FOLLOWS);
            floating.drag(200, 450);
            floating.ready(0);
            floating.lift(450, 900);
            floating.expect(0, "stays");
            var lost = new KeyboardDismissalTest(FLAG_KEYBOARD_FOLLOWS);
            lost.drag(200, 450);
            lost.asked.onCancelled(null);
            lost.send(ACTION_MOVE, 80, 500);
            lost.lift(500, 900);
            lost.expect(0);
            var sheet = new KeyboardDismissalTest(FLAG_KEYBOARD_FOLLOWS);
            sheet.canvas.setRenderRootOverride(1);
            sheet.drag(200, 390);
            sheet.expect(0);
            sheet.send(ACTION_MOVE, 80, 450);
            sheet.send(ACTION_MOVE, 80, 500);
            sheet.lift(500, 900);
            sheet.expect(1);
            if (sheet.asked != null) throw new AssertionError("a moving keyboard in a sheet");
        });
        VelocityTracker.yForTest.clear();
        System.out.println("KeyboardDismissalTest passed");
    }
}
