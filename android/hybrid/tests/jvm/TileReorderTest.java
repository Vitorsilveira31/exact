package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.os.SystemClock;
import android.view.Choreographer;
import android.view.MotionEvent;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

/** A grid of 100-point tiles, three to a row and 8 apart, below a header of 60 in a page, at density 2. */
final class TileReorderTest {
    private static final int PAGE = 1, LIST = 2, TILE = 10, HANDLE = 20;

    private final SceneState scene = new SceneState();
    private final SceneNode page = node(PAGE, 0, 0, 0, 400, 300);
    private final ExactCanvasView canvas;
    private final int count;
    private long time;

    /** [grid] is false for the same boxes in a list that the engine publishes as rows. */
    private TileReorderTest(int count, boolean grid) {
        this.count = count;
        page.setKind(KIND_SCROLL);
        page.setFlags(FLAG_SCROLLS);
        page.setContentHeight(700);
        page.setChildren(new int[] {LIST});
        var list = node(LIST, PAGE, 20, 60, 340, 208);
        var tiles = new int[count];
        for (int i = 0; i < count; i++) {
            tiles[i] = TILE + i;
            node(TILE + i, LIST, i % 3 * 108, i / 3 * 108, 100, 100).setChildren(new int[] {HANDLE + i});
            node(HANDLE + i, TILE + i, 60, 60, 40, 40);
        }
        list.setChildren(tiles);
        scene.setRoots(new int[] {PAGE});
        Native.received.clear();
        Native.stepped = 0;
        Native.siblings = Native.autoscroll = null;
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 2f;
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(2, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        canvas.setSizeForTest(800, 600);
        publish(grid);
    }

    private SceneNode node(int id, int parent, float x, float y, float width, float height) {
        var node = new SceneNode(id);
        node.setParentId(parent);
        node.setX(x);
        node.setY(y);
        node.setWidth(width);
        node.setHeight(height);
        scene.getNodes().put(id, node);
        return node;
    }

    private static void row(ByteBuffer out, int node, int role, int flags, int[] owner, int index, String text) {
        out.putInt(node).put((byte) role).put((byte) flags).putInt(owner[0]).putInt(owner[1]).putInt(index);
        out.putInt(text.length()).putInt(text.length()).put(text.getBytes(StandardCharsets.UTF_8));
    }

    /** Reads the rows as the engine sends them. */
    private void publish(boolean grid) {
        var tail = ByteBuffer.allocate(1000).order(ByteOrder.LITTLE_ENDIAN);
        // No gestures, removed gestures or styles.
        tail.putInt(0).putInt(0).putInt(0).putInt(1 + 2 * count);
        row(tail, LIST, 0, grid ? 4 : 0, new int[2], count, "tiles");
        for (int i = 0; i < count; i++) {
            row(tail, TILE + i, 1, 0, new int[] {LIST, TILE + i}, i, "" + (char) ('a' + i));
            row(tail, HANDLE + i, 2, 0, new int[] {LIST, TILE + i}, i, "");
        }
        ScenePositionsKt.readGestureAndReorderTails(scene, tail.flip(), 0, 0, false, false);
        canvas.syncGesturesFromScene$main();
    }

    /** What the session learns: the viewport with its scroll and range, and then each slot. */
    private static List<String> described() {
        var in = ByteBuffer.wrap(Native.lists).order(ByteOrder.LITTLE_ENDIAN);
        same(List.of(1, LIST), List.of(in.getInt(), in.getInt()), "one list");
        var out = new ArrayList<String>();
        out.add("count " + in.getInt());
        var port = new StringBuilder("port");
        for (int i = 0; i < 7; i++) port.append(' ').append((int) in.getFloat());
        out.add(port.toString());
        same(List.of("tiles", ""), List.of(string(in), string(in)), "the names");
        int slots = in.getInt();
        for (int i = 0; i < (slots & Integer.MAX_VALUE); i++) {
            in.getInt();
            in.getInt();
            var box = new StringBuilder();
            for (int j = 0; j < (slots < 0 ? 4 : 2); j++) box.append(' ').append((int) in.getFloat());
            out.add(string(in) + box);
        }
        return out;
    }

    private static String string(ByteBuffer in) {
        var bytes = new byte[in.getInt()];
        in.get(bytes);
        return new String(bytes, StandardCharsets.UTF_8);
    }

    private static void same(Object expected, Object actual, String label) {
        if (!expected.equals(actual)) throw new AssertionError(label + ": expected " + expected + ", got " + actual);
    }

    /** A contact at a point of the window. */
    private void send(int action, int x, int y) {
        var event = MotionEvent.obtain(1L, time += 20, action, 2 * x, 2 * y, 0);
        event.setPointerIdForTest(7);
        canvas.onTouchEvent(event);
        event.recycle();
    }

    private void frame() {
        SystemClock.setUptimeMillisForTest(SystemClock.uptimeMillis() + 16);
        Choreographer.tick();
    }

    private List<Float> shift(int tile) {
        var transform = canvas.gestureTransform$main(tile);
        return transform == null ? List.of(0f, 0f) : List.of(transform.getTx(), transform.getTy());
    }

    private static void boxes() {
        // Each slot is top, height, left and width in the page's content.
        var five = List.of("count 5", "port 0 0 400 300 0 400 700",
                "a 60 100 20 100", "b 60 100 128 100", "c 60 100 236 100", "d 168 100 20 100", "e 168 100 128 100");
        new TileReorderTest(5, true);
        same(five, described(), "five tiles");
        var six = new ArrayList<>(five);
        six.set(0, "count 6");
        six.add("f 168 100 236 100");
        new TileReorderTest(6, true);
        same(six, described(), "six tiles");
        // A list of rows describes its own box.
        new TileReorderTest(5, false);
        same(List.of("count 5", "port 20 60 340 208 0 0 208", "a 0 100", "b 0 100"), described().subList(0, 4), "rows");
    }

    private static void touch() {
        var test = new TileReorderTest(6, true);
        // The page moved, and nothing in the scene did. The same boxes are 50 higher in the window.
        test.page.setScrollY(50);
        Native.stepped = 2;
        test.send(ACTION_DOWN, 128 + 80, 10 + 80);
        same("port 0 0 400 300 50 400 700", described().get(1), "the page's scroll");
        same("b 60 100 128 100", described().get(3), "a box in the page");
        Native.stepped = 7;
        Native.siblings = new double[] {TILE + 2, -108, 0, TILE + 3, 216, -108, 3};
        test.send(ACTION_MOVE, 208, 90 + 40);
        same(50f, test.page.getScrollY(), "the page under a held tile");
        same(List.of(-108f, 0f), test.shift(TILE + 2), "a tile beside");
        same(List.of(216f, -108f), test.shift(TILE + 3), "a tile that goes up a row");
        Native.siblings = new double[] {2};
        test.send(ACTION_UP, 208, 90 + 40);
        same(List.of("reorder 0 208,90 on " + (HANDLE + 1), "reorder 1 208,130", "reorder 2 208,130"),
                Native.received, "the contact");
        same(List.of(0f, 0f), test.shift(TILE + 3), "a tile after the drop");
        // An incomplete triple must not treat the state flag as a vertical offset.
        Native.siblings = new double[] {TILE, 56, 3};
        test.frame();
        same(List.of(0f, 0f), test.shift(TILE), "a truncated tile");
        // Rows send no sideways offset.
        Native.siblings = new double[] {TILE, 56, 1};
        test.frame();
        same(List.of(0f, 56f), test.shift(TILE), "a row");
    }

    private static void edge() {
        var test = new TileReorderTest(6, true);
        Native.autoscroll = new double[] {LIST, 1, 500};
        // A drag is active, and no tile has moved.
        Native.siblings = new double[] {3};
        test.publish(true);
        test.frame();
        test.frame();
        same(8f, test.page.getScrollY(), "the page after 16 ms at 500 a second");
        same(PAGE, test.canvas.getGestures$main().getAutoScrollListId(), "what scrolls");
        same(true, Native.received.contains("scroll " + LIST), "the session hears of the scroll");
        Native.autoscroll = null;
        test.frame();
        same(0, test.canvas.getGestures$main().getAutoScrollListId(), "nothing scrolls away from the edge");
    }

    private static void screenReader() {
        for (boolean grid : List.of(true, false)) {
            var test = new TileReorderTest(5, grid);
            var provider = test.canvas.getAccessibilityNodeProvider();
            var labels = provider.createAccessibilityNodeInfo(HANDLE + 1).getActionList().stream()
                    .map(action -> action.getLabel()).filter(label -> label != null).toList();
            same(grid ? List.of("Move earlier", "Move later") : List.of("Move up", "Move down"), labels, "the actions");
            provider.performAction(HANDLE + 1, CanvasAccessibility.AX_REORDER_UP, null);
            same(grid ? "Moved earlier" : "Moved up", test.canvas.announcedForTest, "after the first");
            provider.performAction(HANDLE + 1, CanvasAccessibility.AX_REORDER_DOWN, null);
            same(grid ? "Moved later" : "Moved down", test.canvas.announcedForTest, "after the second");
            same(List.of("action 21 0", "action 21 1"), Native.received, "the moves");
        }
    }

    static void run() {
        boxes();
        touch();
        long start = SystemClock.uptimeMillis();
        edge();
        SystemClock.setUptimeMillisForTest(start);
        screenReader();
        Native.siblings = Native.autoscroll = null;
        Native.stepped = 0;
        System.out.println("TileReorderTest passed");
    }
}
