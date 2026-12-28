package exact.android;

import android.content.Context;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

/** What a press and a screen reader find inside a panel in a layout transition. */
final class MovingPanelTest {
    private final CanvasHandoffTest test;
    private final SceneState scene;
    private final ExactCanvasView canvas;

    MovingPanelTest(CanvasHandoffTest test) {
        this.test = test;
        scene = test.scene;
        canvas = test.canvas;
    }

    private PressRipple ripple() {
        try {
            var field = ExactCanvasView.class.getDeclaredField("ripple");
            field.setAccessible(true);
            return (PressRipple) field.get(canvas);
        } catch (ReflectiveOperationException e) {
            throw new AssertionError(e);
        }
    }

    // The ripple draws on a layer of its own, which the canvas keeps on its button.
    void rippleWhileItsPanelMoves() {
        var panel = scene.getNodes().get(1);
        var layer = canvas.getChildAt(0);
        test.owner(ACTION_DOWN, 300);
        panel.setLayoutSample$main(new double[]{0, 0, 400, 800});
        frame();
        test.expect(ripple().getTargetId() == 3 && layer.getTranslationY() == 0,
                "a panel that grows below its button changed the ripple");
        panel.setLayoutSample$main(new double[]{30, 20, 400, 800});
        frame();
        test.expect(ripple().getTargetId() == 3 && layer.getTranslationX() == 30 && layer.getTranslationY() == 20,
                "the ripple stayed where the button was: " + layer.getTranslationX() + "," + layer.getTranslationY());
        test.owner(ACTION_CANCEL, 300);
        test.owner(ACTION_DOWN, 300);
        // In a list the wave starts when the finger lifts.
        test.owner(ACTION_UP, 300);
        test.expect(layer.getTranslationX() == 0, "the next ripple began at the last one's place");
    }

    private void frame() {
        canvas.layoutFrame$main();
        canvas.onDraw(new android.graphics.Canvas());
    }

    enum End { INERT, INERT_WHILE_HELD, PAGE_COVERED, BOX_COVERS, TRANSPARENT, DISABLED, REPLACED }

    /** An action can turn off the page of its own button, as a drawer does. The wave of the tap still ends by itself. */
    void releasedRipple(End end) {
        var panel = scene.getNodes().get(1);
        test.list.setKind(KIND_PRESSABLE);
        test.list.setFlags(FLAG_PRESSABLE);
        test.owner(ACTION_DOWN, 300);
        if (end != End.INERT_WHILE_HELD) test.owner(ACTION_UP, 300);
        panel.setInert(true);
        test.list.setInert(true);
        switch (end) {
            case PAGE_COVERED -> panel.setFlags(FLAG_COVERED);
            case BOX_COVERS -> {
                var drawer = new SceneNode(5);
                drawer.setWidth(400);
                drawer.setHeight(700);
                drawer.setBgColor(0xFFFFFFFF);
                scene.getNodes().put(5, drawer);
                scene.setRoots(new int[]{1, 5});
            }
            case TRANSPARENT -> panel.setOpacity(0);
            case DISABLED -> test.list.setFlags(FLAG_PRESSABLE | FLAG_DISABLED);
            case REPLACED -> test.list.setGeneration(9);
            default -> {}
        }
        canvas.onSceneUpdated();
        canvas.onDraw(new android.graphics.Canvas());
        test.expect(ripple().getTargetId() == (end == End.INERT ? 3 : 0), "the ripple after " + end);
    }

    void boundsInsideAMovingPanel() {
        var panel = scene.getNodes().get(1);
        panel.setBorderRight(1);
        panel.setBorderBottom(1);
        panel.setClipEnabled(true);
        panel.setClipW(399);
        panel.setClipH(699);
        var button = new SceneNode(4);
        button.setKind(KIND_BOX);
        button.setParentId(1);
        button.setFlags(FLAG_PRESSABLE);
        button.setLabel("Close");
        button.setX(10);
        button.setY(40);
        button.setWidth(200);
        button.setHeight(40);
        panel.setChildren(new int[]{4});
        scene.getNodes().put(4, button);
        panel.setLayoutSample$main(new double[]{0, 0, 120, 62});
        canvas.layoutFrame$main();
        var bounds = new android.graphics.Rect();
        canvas.getAccessibilityNodeProvider().createAccessibilityNodeInfo(4).getBoundsInScreen(bounds);
        test.expect(bounds.equals(new android.graphics.Rect(10, 40, 119, 61)), "bounds inside a moving panel " + bounds);
    }

    static void rippleHostReportsItsFrames() {
        for (boolean hardware : new boolean[]{true, false}) {
            var view = new android.view.View(new Context());
            view.hardwareForTest = hardware;
            int[] queued = {0};
            new ViewRippleHost(view).invalidate(() -> queued[0]++);
            if (queued[0] != (hardware ? 0 : 1)) throw new AssertionError("only a software frame is taken as queued");
            view.getViewTreeObserver().dispatchFrameCommitForTest();
            if (queued[0] != 1) throw new AssertionError("a frame reports once that it is queued: " + queued[0]);
        }
    }
}
