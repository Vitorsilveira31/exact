package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.graphics.RenderNode;
import android.os.SystemClock;
import android.view.MotionEvent;
import exact.android.images.ImageStore;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

// Draws and drags a shelf that shows 8 dp past its edges. One dp is one pixel. The shelf stands
// from 100 to 220 in a page that scrolls.
final class ScrollClipTest {
    private final Context context = new Context();
    private final SceneState scene = new SceneState();
    private final SceneNode page = scroller(3, 1);
    private final SceneNode shelf = scroller(4, 3);
    private final ExactCanvasView canvas;
    private long now = 1000;

    private ScrollClipTest() {
        context.getResources().getDisplayMetrics().density = 1f;
        var root = new SceneNode(1);
        root.setWidth(400);
        root.setHeight(700);
        root.setChildren(new int[]{3});
        scene.getNodes().put(1, root);
        scene.setRoots(new int[]{1});
        page.setHeight(700);
        page.setContentHeight(2000);
        page.setChildren(new int[]{4});
        shelf.setY(100);
        shelf.setHeight(120);
        shelf.setContentWidth(1200);
        shelf.setContentHeight(120);
        shelf.setClipPastY$main(8);
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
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

    private static void check(boolean ok, String why) {
        if (!ok) throw new AssertionError(why);
    }

    private void send(int action, float x, float y) {
        now += 16;
        SystemClock.setUptimeMillisForTest(now);
        var event = MotionEvent.obtain(1, now, action, x, y, 0);
        canvas.onTouchEvent(event);
        event.recycle();
    }

    /** Drags from [y] by this much, and returns how far the shelf and the page have moved. */
    private static List<Boolean> drag(float y, float dx, float dy) {
        return drag(new ScrollClipTest(), y, dx, dy);
    }

    private static List<Boolean> drag(ScrollClipTest test, float y, float dx, float dy) {
        test.send(ACTION_DOWN, 200, y);
        for (int i = 1; i <= 4; i++) test.send(ACTION_MOVE, 200 + dx * i / 4, y + dy * i / 4);
        test.send(ACTION_CANCEL, 200 + dx, y + dy);
        return List.of(test.shelf.getScrollX() > 0, test.page.getScrollY() > 0);
    }

    private List<String> clips() {
        var screen = new Canvas() {
            @Override public boolean isHardwareAccelerated() { return false; }
        };
        canvas.draw(screen);
        var clips = new ArrayList<String>();
        for (var op : screen.ops) {
            if (op.op.equals("clipRect")) clips.add((int) op.l + " " + (int) op.t + " " + (int) op.r + " " + (int) op.b);
        }
        return clips;
    }

    private static void drawsPastTheEdges() {
        var test = new ScrollClipTest();
        var wide = test.clips();
        check(wide.containsAll(List.of("0 0 400 700", "0 -8 400 128")),
                "the page keeps its clip and the shelf draws past its own: " + wide);

        test.shelf.setClipPastY$main(0);
        var plain = test.clips();
        check(plain.contains("0 0 400 120"), "without a margin: " + plain);
    }

    /** A stretch records the viewport, and a recording ends at its bounds. */
    private static void stretchesWhatIsPastTheEdges() {
        var test = new ScrollClipTest();
        var layers = new ArrayList<RenderNode>();
        var screen = new Canvas() {
            @Override public void drawRenderNode(RenderNode node) {
                layers.add(node);
            }
        };
        test.context.edgeStretched = true;
        test.canvas.getEdges$main().draw(screen, 4, 400, 120, 0, 8, target -> {
            target.drawRect(0, 0, 400, 128, new android.graphics.Paint());
            return Unit.INSTANCE;
        });
        check(layers.size() == 1 && layers.get(0).top == -8 && layers.get(0).bottom == 128, "the recording cuts the shadow");
        var first = layers.get(0).recorded.ops.get(0);
        check(first.op.equals("translate") && first.t == 8, "the recording starts at the shelf's own edge");
    }

    private static void dragsKeepTheEdges() {
        check(drag(210, -120, 0).equals(List.of(true, false)), "a sideways drag on the shelf");
        for (float y : new float[]{96, 224}) {
            check(drag(y, -120, 0).equals(List.of(false, false)), "a sideways drag on the shadow at " + y);
            check(drag(y, 0, -80).equals(List.of(false, true)), "a drag up on the shadow at " + y);
        }
        // Seed: a shelf whose box grows with its paint takes the drag.
        var grown = new ScrollClipTest();
        grown.shelf.setY(92);
        grown.shelf.setHeight(136);
        check(drag(grown, 224, -120, 0).equals(List.of(true, false)), "a widened box passed for the shelf's own");
    }

    static void run() {
        drawsPastTheEdges();
        SdkLevel.at(31, ScrollClipTest::stretchesWhatIsPastTheEdges);
        dragsKeepTheEdges();
        System.out.println("ScrollClipTest passed");
    }
}
