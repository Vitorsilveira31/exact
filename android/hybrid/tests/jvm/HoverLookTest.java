package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.os.SystemClock;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.widget.FrameLayout;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import kotlin.Unit;
import static android.view.MotionEvent.*;
import static exact.android.SceneKt.*;

// Move a pointer over the production canvas and its editors, and read the paint. The easing stand-in is linear.
final class HoverLookTest {
    private static final int GREY = 0xFF808080, WHITE = 0xFFFFFFFF, RED = 0xFFFF0000, BLACK = 0xFF000000;
    private static final int OPACITY = 1, SCALE = 2, BACKGROUND = 4, INK = 8, TOP = 16, LEFT_FOLLOWS_INK = 2048;

    private final Context context = new Context();
    private final SceneState scene = new SceneState();
    private final SceneNode port = box(1, 0, 0, 400, 700);
    private final SceneNode first = box(2, 1, 0, 200, 100);
    private final SceneNode second = box(3, 1, 100, 200, 100);
    private final SceneNode child = box(4, 2, 20, 40, 20);
    /** The window, which reaches below the canvas as it does below a sheet. */
    private final FrameLayout root = new FrameLayout(context);
    private final FieldScrollLayout parent = new FieldScrollLayout(context);
    private final ExactCanvasView canvas;
    private int reports, overlayFill;
    private long now = 1000;

    private HoverLookTest() {
        context.getResources().getDisplayMetrics().density = 1f;
        scene.setRoots(new int[]{1});
        port.setChildren(new int[]{2, 3});
        first.setChildren(new int[]{4});
        for (var node : new SceneNode[]{first, second, child}) node.setBgColor(GREY);
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> { reports++; return Unit.INSTANCE; },
                (id, y) -> { reports++; return Unit.INSTANCE; },
                (rev, id, gen, kind, value) -> { reports++; return Unit.INSTANCE; },
                () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
        canvas.setVideoTransformListener$main(() -> { overlayFill = first.getBgColor(); return Unit.INSTANCE; });
        parent.addView(canvas, new FrameLayout.LayoutParams(400, 700));
        root.addView(parent, new FrameLayout.LayoutParams(400, 700));
        SystemClock.setUptimeMillisForTest(now);
    }

    private SceneNode box(int id, int parent, float y, float width, float height) {
        var node = new SceneNode(id);
        node.setParentId(parent);
        node.setY(y);
        node.setWidth(width);
        node.setHeight(height);
        scene.getNodes().put(id, node);
        return node;
    }

    /** The look of [node] while the pointer is over [owner]. */
    private void look(SceneNode node, int owner, int inkOwner, int flags, float opacity, float scale, int colour) {
        var row = ByteBuffer.allocate(50).put((byte) 0x29).putInt(flags).putInt(owner).putInt(inkOwner)
                .putFloat(opacity).putFloat(scale).putFloat(scale).putInt(colour);
        for (int side = 0; side < 4; side++) row.putInt(colour);
        row.putInt(colour).put((byte) 0);
        scene.readHover$main(node, row.flip());
        check(row.position() == 49, "the hover record left the field tag unread");
    }

    private void fill(SceneNode node, int owner) { look(node, owner, 0, BACKGROUND, 1f, 1f, WHITE); }

    private static void check(boolean ok, String why) {
        if (!ok) throw new AssertionError(why);
    }

    private void pointer(int action, float y, int source) {
        var event = MotionEvent.obtain(1, now, action, 10, y, 0);
        event.setSource(source);
        if (action < ACTION_HOVER_MOVE) root.dispatchTouchEvent(event);
        else root.dispatchGenericMotionEvent(event);
        event.recycle();
    }

    private void hover(float y) { pointer(ACTION_HOVER_MOVE, y, InputDevice.SOURCE_MOUSE); }

    private void after(long ms) {
        canvas.getViewTreeObserver().dispatchFrameCommitForTest();
        now += ms;
        SystemClock.setUptimeMillisForTest(now);
        for (var task : new Runnable[]{canvas.frameForTest, canvas.delayedForTest}) {
            if (task == null) continue;
            if (canvas.frameForTest == task) canvas.frameForTest = null;
            if (canvas.delayedForTest == task) canvas.delayedForTest = null;
            task.run();
        }
    }

    private Canvas draw() {
        var before = java.util.List.of(first.getBgColor(), second.getBgColor(), child.getBgColor(), first.getTextFlags());
        var target = new Canvas() {
            @Override public boolean isHardwareAccelerated() { return false; }
        };
        canvas.onDraw(target);
        check(before.equals(java.util.List.of(first.getBgColor(), second.getBgColor(), child.getBgColor(), first.getTextFlags())),
                "a look stayed on the scene");
        return target;
    }

    /** The alpha and colour of the box whose top shows at [y] on the screen. */
    private String paint(float y) {
        var saved = new java.util.ArrayDeque<float[]>();
        float top = 0, alpha = 255;
        for (var op : draw().ops) {
            if (op.op.startsWith("save")) saved.push(new float[]{top, alpha});
            if (op.op.startsWith("saveLayer")) alpha = op.alpha;
            if (op.op.equals("translate")) top += op.t;
            while (op.op.equals("restore") && saved.size() >= op.alpha) {
                top = saved.peek()[0];
                alpha = saved.pop()[1];
            }
            if ((op.op.equals("drawRect") || op.op.equals("drawPath")) && top + op.t == y) {
                return String.format("%d %08x", (int) alpha, op.color);
            }
        }
        return "nothing";
    }

    private static final String RESTING = "255 ff808080", LOOK = "255 ffffffff";

    private void expect(String first, String second, String when) {
        var got = paint(0) + ", " + paint(100);
        check(got.equals(first + ", " + second), when + ": expected " + first + ", " + second + ", got " + got);
    }

    private static void entersAndLeaves() {
        var t = new HoverLookTest();
        t.fill(t.first, 2);
        t.fill(t.second, 3);
        t.expect(RESTING, RESTING, "without a pointer");
        t.hover(5);
        t.expect(LOOK, RESTING, "over the first");
        check(t.overlayFill == WHITE, "a view over the canvas kept the resting fill");
        t.hover(25);
        t.expect(LOOK, RESTING, "over what the first holds");
        t.hover(150);
        t.expect(RESTING, LOOK, "over the second");
        t.pointer(ACTION_HOVER_EXIT, 150, InputDevice.SOURCE_MOUSE);
        t.after(60);
        t.expect(RESTING, RESTING, "after the pointer left the window");
        t.hover(5);
        t.expect(LOOK, RESTING, "back in the window");
        t.hover(750);
        t.after(60);
        t.expect(RESTING, RESTING, "beside the canvas in the same window");
        check(t.canvas.frameForTest == null, "a look without a transition asked for frames");
        check(t.reports == 0, "the pointer reached the session");
    }

    /** A finger rests nowhere. Touch exploration sends its moves as a hover too. */
    private static void onlyPointers() {
        var t = new HoverLookTest();
        t.fill(t.first, 2);
        t.pointer(ACTION_HOVER_ENTER, 5, InputDevice.SOURCE_TOUCHSCREEN);
        t.expect(RESTING, RESTING, "a finger that explores");
        t.pointer(ACTION_HOVER_EXIT, 5, InputDevice.SOURCE_TOUCHSCREEN);
        t.pointer(ACTION_DOWN, 5, InputDevice.SOURCE_TOUCHSCREEN);
        t.expect(RESTING, RESTING, "a finger that touches");
        t.pointer(ACTION_CANCEL, 5, InputDevice.SOURCE_TOUCHSCREEN);
        t.pointer(ACTION_HOVER_ENTER, 5, InputDevice.SOURCE_TOUCHSCREEN | InputDevice.SOURCE_STYLUS);
        t.expect(LOOK, RESTING, "a stylus above the glass");
    }

    /** The system ends the hover before a button goes down and begins it again after the button lifts. */
    private static void staysThroughAClick() {
        var t = new HoverLookTest();
        t.first.setFlags(FLAG_PRESSABLE);
        t.fill(t.first, 2);
        var press = ByteBuffer.allocate(14).put((byte) (0x10 | 8)).putFloat(1f).putFloat(1f).putInt(RED).put((byte) 0);
        t.scene.readPress$main(t.first, press.flip());
        t.hover(5);
        t.pointer(ACTION_HOVER_EXIT, 5, InputDevice.SOURCE_MOUSE);
        t.expect(LOOK, RESTING, "before the button goes down");
        t.pointer(ACTION_DOWN, 5, InputDevice.SOURCE_MOUSE);
        check(t.canvas.delayedForTest == null, "a click takes the look away");
        t.after(120);
        t.expect("255 ffff0000", RESTING, "the press goes over the pointer");
        t.pointer(ACTION_UP, 5, InputDevice.SOURCE_MOUSE);
        t.hover(5);
        t.after(120);
        t.after(120);
        t.expect(LOOK, RESTING, "after the click");
        check(t.reports == 1, "the click reported " + t.reports + " events");
        t.pointer(ACTION_DOWN, 5, InputDevice.SOURCE_MOUSE);
        t.pointer(ACTION_UP, 690, InputDevice.SOURCE_MOUSE);
        t.after(240);
        t.after(240);
        t.expect(RESTING, RESTING, "a button that lifts outside the window");
    }

    /** Rows that move under a still pointer hand the look on in the same frame. */
    private static void followsTheScroll() {
        var t = new HoverLookTest();
        t.port.setKind(KIND_SCROLL);
        t.port.setFlags(FLAG_SCROLLS);
        t.port.setContentHeight(1400);
        t.fill(t.first, 2);
        t.fill(t.second, 3);
        t.hover(5);
        t.expect(LOOK, RESTING, "before the scroll");
        t.port.setScrollY(100);
        check(t.paint(0).equals(LOOK), "the row that arrived shows " + t.paint(0));
        t.after(16);
        t.port.setScrollY(0);
        t.expect(LOOK, RESTING, "back at the start");
    }

    private static void namedChildAndText() {
        var t = new HoverLookTest();
        t.fill(t.child, 2);
        t.look(t.first, 2, 2, INK | TOP | LEFT_FOLLOWS_INK, 1f, 1f, RED);
        t.first.setBorderColorLeft(BLACK);
        t.first.setBorderColorRight(BLACK);
        t.expect(RESTING, RESTING, "at rest");
        check(t.paint(20).equals(RESTING), "a named child at rest");
        t.hover(95);
        check(t.paint(20).equals(LOOK), "a named child under the pointer's element: " + t.paint(20));
        t.canvas.withLooks$main(() -> {
            check(t.first.getTextColor() == RED && t.first.getHasTextColor(), "the text colour");
            check(t.first.getBorderColorTop() == RED && t.first.getBorderColorLeft() == RED, "the sides of a border");
            check(t.first.getBorderColorRight() == BLACK, "a side that the look leaves alone");
            return Unit.INSTANCE;
        });
        check(!t.first.getHasTextColor() && t.first.getBorderColorLeft() == BLACK, "the look stayed on the text");
        t.hover(150);
        check(t.paint(20).equals(RESTING), "a named child after the pointer left");
    }

    private static CanvasMotion fades(float seconds, float delay, int curve, float... p) {
        var timing = new CanvasTiming(curve, seconds, delay, p.length > 0 ? p[0] : 0, p.length > 0 ? p[1] : 0, p.length > 0 ? p[2] : 0, 0);
        return new CanvasMotion(0, 0, 0, 0, 0, 1, null, timing, null, 0, 0, 0, null, 0, 1, null);
    }

    private static void transitions() {
        var t = new HoverLookTest();
        t.look(t.first, 2, 0, OPACITY, 0.5f, 1f, 0);
        t.first.setMotion$main(fades(0.2f, 0, 0));
        t.hover(5);
        t.expect(RESTING, RESTING, "a transition begins at rest");
        t.after(100);
        t.expect("191 ff808080", RESTING, "halfway in");
        t.hover(150);
        t.after(50);
        t.expect("223 ff808080", RESTING, "a way back takes the time that it needs");
        t.after(50);
        t.expect(RESTING, RESTING, "back at rest");
        check(t.canvas.frameForTest == null, "a finished transition asked for frames");
        t.first.setMotion$main(fades(0.1f, 0.1f, 0));
        t.hover(5);
        t.after(100);
        t.expect(RESTING, RESTING, "during a delay");
        t.after(100);
        t.expect("128 ff808080", RESTING, "after a delay");
        t.hover(150);
        t.after(300);
        t.first.setMotion$main(fades(0f, 0f, 5, 100f, 10f, 1f));
        t.hover(5);
        t.after(300);
        var passed = Integer.parseInt(t.paint(0).split(" ")[0]);
        check(passed < 128, "a spring passes its end: " + passed);
        t.after(5000);
        t.expect("128 ff808080", RESTING, "a spring comes to rest");
        check(t.canvas.frameForTest == null, "a spring at rest asked for frames");
    }

    /** An element that shows only under the pointer takes no touches while it is hidden. */
    private static void hiddenAtRest() {
        var t = new HoverLookTest();
        t.first.setOpacity(0f);
        t.look(t.first, 2, 0, OPACITY | SCALE, 1f, 0.5f, 0);
        check(t.paint(0).equals("nothing"), "hidden at rest: " + t.paint(0));
        t.hover(5);
        check(t.paint(0).equals(RESTING), "under the pointer: " + t.paint(0));
        check(t.canvas.gestureTransform$main(2).getScale() == 0.5f, "views over the canvas ignore the scale");
        check(!CanvasPointerKt.hitTest(t.canvas, 5, 5, 0, false).getHitAny(), "a hidden element took a touch");
    }

    private static void sceneChanges() {
        for (int change = 0; change < 4; change++) {
            var t = new HoverLookTest();
            t.fill(t.first, 2);
            t.hover(5);
            if (change == 0) t.first.setFlags(FLAG_DISABLED);
            if (change == 1) t.scene.readHover$main(t.first, ByteBuffer.wrap(new byte[1]));
            if (change == 2) {
                t.port.setChildren(new int[]{3});
                t.scene.getNodes().remove(2);
                t.second.setY(0);
            }
            if (change == 3) t.canvas.detachForTest();
            else t.canvas.onSceneUpdated();
            check(t.paint(0).equals(RESTING), "change " + change + " kept the look");
        }
        var t = new HoverLookTest();
        t.hover(5);
        t.fill(t.first, 2);
        t.canvas.onSceneUpdated();
        t.expect(LOOK, RESTING, "a look that arrives under the pointer");
    }

    /** The editor is a view of its own in front of the canvas, and the pointer is over it. */
    private static void editor() {
        var t = new HoverLookTest();
        var field = t.box(5, 1, 300, 100, 40);
        field.setKind(KIND_FIELD);
        field.setBgColor(GREY);
        field.setBorderTop(1);
        field.setBorderColorTop(GREY);
        t.port.setChildren(new int[]{2, 3, 5});
        t.scene.getEditableIds().add(5);
        t.look(field, 5, 0, BACKGROUND | TOP, 1f, 1f, RED);
        var host = new ExactFieldHost(t.context, "test", t.parent, t.scene, t.canvas, () -> true, null,
                (i, r, g, v, s, done) -> {}, (i, r, g, v, s, done) -> {},
                (i, r, g, focus) -> Unit.INSTANCE, () -> false);
        var edit = new GrowingEditText(t.context);
        t.parent.addView(edit, new FrameLayout.LayoutParams(0, 0));
        var binding = host.new FieldBinding(5, edit, null);
        binding.setGeneration(field.getGeneration());
        binding.fieldHints = 0;
        host.bindings.put(5, binding);
        host.sync(false);
        check(binding.getBgColor() == GREY, "the editor at rest");
        t.hover(310);
        check(binding.getBgColor() == RED && binding.getBorderColor() == RED, "the editor under the pointer");
        host.sync(false);
        check(binding.getBgColor() == RED, "a scroll took the look of the editor");
        t.hover(5);
        check(binding.getBgColor() == GREY && binding.getBorderColor() == GREY, "the editor after the pointer left");
    }

    static void run() {
        entersAndLeaves();
        onlyPointers();
        staysThroughAClick();
        followsTheScroll();
        namedChildAndText();
        transitions();
        hiddenAtRest();
        sceneChanges();
        editor();
        System.out.println("HoverLookTest passed");
    }
}
