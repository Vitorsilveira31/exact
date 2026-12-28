package exact.android;

import android.animation.ValueAnimator;
import android.content.Context;
import android.os.SystemClock;
import android.view.Choreographer;
import android.view.MotionEvent;
import android.view.View;
import java.lang.reflect.Field;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import kotlin.Unit;
import static android.view.MotionEvent.*;

// Run the full controller with a recording boundary in place of JNI.
public final class GestureHandoffTest {
    private static Field field(String name) throws ReflectiveOperationException {
        Field field = GestureController.class.getDeclaredField(name);
        field.setAccessible(true);
        return field;
    }

    @SuppressWarnings("unchecked")
    private static GestureController begin() throws ReflectiveOperationException {
        View view = new View(new Context());
        view.setSizeForTest(400, 700);
        var controller = new GestureController(view, new SceneState(), 1f, 16f,
                (id, kind, data) -> Unit.INSTANCE, (node, scroll) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        field("handle").setLong(controller, 1L);
        var bindings = (Map<Integer, MotionBinding>) field("registrations").get(controller);
        bindings.put(1, new MotionBinding(1, "", 12, 1, List.of(), 0));
        var bounds = (Map<Integer, float[]>) field("handoffBounds").get(controller);
        bounds.put(1, new float[]{0f, 100f});
        Native.received.clear();
        send(controller, ACTION_DOWN, 7, 20, -1, 0);
        send(controller, ACTION_POINTER_DOWN | (1 << 8), 7, 20, 11, 90);
        return controller;
    }

    private static void send(GestureController controller, int action, int id, int y, int other, int otherY) {
        MotionEvent event = MotionEvent.obtain(1L, 20L, action, id, y, 0);
        event.setPointerIdForTest(id);
        event.setSecondForTest(other, other, otherY);
        if (action == ACTION_DOWN) controller.rememberTouchOrigin$main(event);
        controller.onTouchEvent(event, new int[]{1}, 3);
        event.recycle();
    }

    private static void expect(String... samples) {
        if (!Native.received.equals(List.of(samples))) {
            throw new AssertionError("handoff owner expected " + List.of(samples) + ", got " + Native.received);
        }
    }

    @SuppressWarnings("unchecked")
    private static void reducedMotion(boolean changeDuringReturn) throws ReflectiveOperationException {
        var c = begin();
        var samples = (Map<Integer, GestureController.TransformState>) field("transforms").get(c);
        samples.put(1, new GestureController.TransformState());
        Native.active = true;
        send(c, ACTION_MOVE, 7, 48, 11, 90);
        long start = SystemClock.uptimeMillis();
        SystemClock.setUptimeMillisForTest(start + 16);
        Choreographer.tick();
        if (Native.still || !Choreographer.hasPending()) throw new AssertionError("held frame");

        ValueAnimator.enabled = changeDuringReturn;
        send(c, ACTION_POINTER_UP, 7, 50, 11, 90);
        if (Native.still == changeDuringReturn) throw new AssertionError("release preference");
        if (changeDuringReturn) {
            ValueAnimator.enabled = false;
            Choreographer.tick();
            if (!Native.still) throw new AssertionError("frame preference");
        }
        SystemClock.setUptimeMillisForTest(start);
        ValueAnimator.enabled = true;
        if (Choreographer.hasPending()) throw new AssertionError("inactive gesture scheduled a frame");
        if (field("lastFrameS").getDouble(c) != 0) throw new AssertionError("stale frame time");
    }

    @SuppressWarnings("unchecked")
    private static void movingCanvas() throws ReflectiveOperationException {
        var scene = new SceneState();
        scene.getNodes().put(1, new SceneNode(1));
        var c = new GestureController(new View(new Context()), scene, 2f, 16f,
                (id, kind, data) -> Unit.INSTANCE, (node, scroll) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        field("handle").setLong(c, 1L);
        var bindings = (Map<Integer, MotionBinding>) field("registrations").get(c);
        bindings.put(1, new MotionBinding(1, "tap(taps=2)", 0, 1, List.of(), 0));
        Native.received.clear();
        send(c, ACTION_DOWN, 7, 40, -1, 0);
        var up = MotionEvent.obtain(1L, 40L, ACTION_UP, 7, 40, 0);
        up.setPointerIdForTest(7);
        up.setLocation(7, 80);
        c.onTouchEvent(up, new int[]{1}, 0);
        up.recycle();
        expect("7:0:20", "7:2:20");
        if (Native.liftY != 40) throw new AssertionError("expected local y=40, got " + Native.liftY);
    }

    // A knee in percent takes the layout width in dp once, before the contact.
    @SuppressWarnings("unchecked")
    private static void measuredWidth() throws ReflectiveOperationException {
        var scene = new SceneState();
        var c = new GestureController(new View(new Context()), scene, 2f, 16f,
                (id, kind, data) -> Unit.INSTANCE, (node, scroll) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        field("handle").setLong(c, 1L);
        var bindings = (Map<Integer, MotionBinding>) field("registrations").get(c);
        String[] knees = {"25%", "64"};
        for (int id = 1; id <= 2; id++) {
            var node = new SceneNode(id);
            node.setWidth(320);
            scene.getNodes().put(id, node);
            bindings.put(id, new MotionBinding(1, "swipe(both, knee=" + knees[id - 1] + ")", 0, id, List.of(), 0));
        }
        Native.received.clear();
        for (int width : new int[] {320, 600}) {
            scene.getNodes().get(1).setWidth(width);
            var event = MotionEvent.obtain(1L, 20L, ACTION_DOWN, 7, 40, 0);
            event.setPointerIdForTest(7);
            c.onTouchEvent(event, new int[] {2, 1}, 0);
            event.recycle();
            scene.getNodes().get(1).setWidth(40);
            send(c, ACTION_MOVE, 7, 60, -1, 0);
            send(c, ACTION_UP, 7, 60, -1, 0);
        }
        expect("width 1 320.0", "7:0:20", "7:1:30", "7:2:30", "width 1 600.0", "7:0:20", "7:1:30", "7:2:30");
    }

    // A choice of cues changes under the finger. Another gesture ends the contact.
    @SuppressWarnings("unchecked")
    private static void changedCues() throws ReflectiveOperationException {
        var scene = new SceneState();
        var node = new SceneNode(1);
        scene.getNodes().put(1, node);
        scene.getGestureNodeIds().add(1);
        var c = new GestureController(new View(new Context()), scene, 1f, 16f,
                (id, kind, data) -> Unit.INSTANCE, (n, scroll) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        node.setGestureSpec("swipe(both, haptic=none)");
        c.syncFromScene();
        Native.received.clear();
        send(c, ACTION_DOWN, 7, 20, -1, 0);
        node.setGestureSpec("swipe(both, haptic=both)");
        c.syncFromScene();
        send(c, ACTION_MOVE, 7, 60, -1, 0);
        String cues = "retune 1 swipe(both, haptic=none) > swipe(both, haptic=both)";
        expect("7:0:20", cues, "7:1:60");
        c.syncFromScene();
        node.setGestureSpec("swipe(both, knee=80, haptic=both)");
        c.syncFromScene();
        send(c, ACTION_UP, 7, 60, -1, 0);
        expect("7:0:20", cues, "7:1:60",
                "retune 1 swipe(both, haptic=both) > swipe(both, knee=80, haptic=both)", "7:3:0");
        node.setGestureSpec("swipe(both, commit=110)");
        c.syncFromScene();
        Native.replacing = false;
        node.setGestureSpec("swipe(both, commit=120)");
        c.syncFromScene();
        if (!Native.replacing || !node.getGestureSpec().equals(Native.registered)) {
            throw new AssertionError("the new swipe must keep the open card's position");
        }
        node.setGeneration(2);
        c.syncFromScene();
        if (Native.replacing) throw new AssertionError("a recycled card kept the old position");
    }

    public static void main(String[] args) throws ReflectiveOperationException {
        WindowBarsTest.run();
        DisplayCornerTest.run();
        ScreenTurnTest.run();
        PointersTest.run();
        movingCanvas();
        changedCues();
        measuredWidth();
        var c = begin();
        // The owner moved to index 1. Lifting it must finish the sheet exactly once.
        send(c, ACTION_MOVE, 11, 91, 7, 48);
        send(c, ACTION_POINTER_UP | (1 << 8), 11, 92, 7, 50);
        send(c, ACTION_MOVE, 11, 122, -1, 0);
        send(c, ACTION_UP, 11, 124, -1, 0);
        expect("7:0:20", "7:1:48", "7:2:50");

        c = begin();
        send(c, ACTION_POINTER_UP | (1 << 8), 7, 20, 11, 90);
        send(c, ACTION_MOVE, 7, 25, -1, 0);
        send(c, ACTION_UP, 7, 25, -1, 0);
        expect("7:0:20", "7:1:25", "7:3:25");

        c = begin();
        send(c, ACTION_MOVE, 7, 5, 11, 90);
        send(c, ACTION_POINTER_UP, 7, 4, 11, 91);
        send(c, ACTION_MOVE, 11, 120, -1, 0);
        send(c, ACTION_UP, 11, 122, -1, 0);
        expect("7:0:20", "7:3:5");
        c = begin();
        send(c, ACTION_MOVE, 11, 121, -1, 0);
        send(c, ACTION_UP, 11, 122, -1, 0);
        expect("7:0:20", "7:3:0");
        reducedMotion(true);
        reducedMotion(false);
        CanvasContactTest.full();
        CanvasHandoffTest.run();
        PressFeedbackTest.run();
        KeyframesTest.run();
        HoverLookTest.run();
        KeyboardDismissalTest.run();
        ScrollDragsTest.run();
        SnapChangesTest.run();
        PinchTest.run();
        InterruptedScrollTest.run();
        RevealResultsTest.run();
        PullRefreshTest.run();
        TileReorderTest.run();
        ExitMotionTest.run();
        SlidingPagesTest.run();
        ScrollClipTest.run();
        ScrollZoomTest.run();
        KeySurfaceTest.run();
        PhotoTimingTest.run();
        System.out.println("GestureHandoffTest passed");
    }
}

final class Native {
    static long appAuthEpoch(long app) { return 0; }
    static final List<String> received = new ArrayList<>();

    static long gestureCreate(double touchSlop) { return 1L; }
    static final java.util.Set<Long> handoff = new java.util.HashSet<>();
    static boolean replacing;
    static String registered;
    static void gestureUnregister(long handle, long id, boolean replacement) {
        replacing = replacement;
        handoff.remove(id);
    }
    static int gestureRegisterDsl(long handle, long id, String spec, boolean height) {
        registered = spec;
        if (spec.contains("scroll=handoff")) handoff.add(id);
        else handoff.remove(id);
        return 1;
    }
    static boolean gestureRetune(long handle, long id, String from, String to) {
        received.add("retune " + id + " " + from + " > " + to);
        String cues = ", haptic=\\w+";
        return from.replaceAll(cues, "").equals(to.replaceAll(cues, ""));
    }
    static void gestureMeasure(long handle, long id, double width) {
        received.add("width " + id + " " + width);
    }
    /** The last description of the lists, and what the reorder session answers. */
    static byte[] lists;
    static int stepped;
    static double[] siblings, autoscroll;

    static boolean gestureSyncReorder(long handle, byte[] data, double now) {
        lists = data;
        return autoscroll != null;
    }
    static int gestureReorderStepPointer(long handle, int id, int phase, double x, double y, double time, long[] hits) {
        received.add("reorder " + phase + " " + (int) x + "," + (int) y + (hits.length > 0 ? " on " + hits[0] : ""));
        return stepped;
    }
    static boolean gestureReorderStepScroll(long handle, long list, double y, double now) {
        received.add("scroll " + list);
        return true;
    }
    static String[] gestureReorderActions(long handle, long id) { return new String[] {"3"}; }
    static boolean gestureReorderStepAction(long handle, long id, int kind, long list, double now) {
        received.add("action " + id + " " + kind);
        return true;
    }

    static boolean gestureHandoffBounds(long handle, long id, double[] bounds) {
        if (!handoff.contains(id)) return false;
        bounds[1] = 100;
        return true;
    }

    static boolean active, still, observedStill;

    static void gestureSetStill(long handle, boolean reduced) { still = reduced; }

    static int gestureAdvance(long handle, double now, boolean reduced) {
        still = reduced;
        return 0;
    }

    /** Each style call: the node, the property, the curve and the first value. */
    public static final List<String> styles = new ArrayList<>();
    private static final Map<String, Double> targets = new java.util.HashMap<>();
    /** The order of timings and values that the controller gives to gestures, while a test records it. */
    static List<String> motion;
    static boolean gestureSetClocks(long handle, long id, double[] rows, double now) {
        if (motion != null) {
            motion.add(id + " clocks " + (rows == null ? "none" : rows[0] + " " + rows[7] + " " + rows[14]));
        }
        return true;
    }
    static boolean gestureObserveStyle(long handle, long id, int prop, double x, double y, double z, double w,
            double width, double height, double now) {
        String share = z == 0 && w == 0 ? "" : " " + z + "% " + w + "% of " + width + " " + height;
        if (motion != null) motion.add(id + " " + prop + " " + x + share);
        observedStill = still;
        Double last = targets.put(id + ":" + prop, x);
        return last == null || last != x;
    }

    static double[] style;
    /** Without animations, an element that a finger lets go is at rest in the next sample. */
    static boolean landsOnLift;
    static boolean gestureSetBoxStyle(long handle, long id, int prop, double x, double y, double z,
            double w, double width, double height, int curve, double duration, double delay,
            double p1, double p2, double p3, double p4, double now) {
        styles.add(id + " " + prop + " " + curve + " " + x);
        if (curve == -2) return true;
        if (prop == 0 && (width != 200 || height != 80)) throw new AssertionError("wrong translation box");
        if (prop != 1) received.add(prop + ":" + curve + ":" + x);
        return true;
    }
    static boolean gestureReorderAutoscroll(long handle, double[] sample) {
        if (autoscroll != null) System.arraycopy(autoscroll, 0, sample, 0, 3);
        return autoscroll != null;
    }

    static boolean gestureSampleTransform(long handle, long id, double now, double[] sample) {
        if (style != null) {
            System.arraycopy(style, 0, sample, 0, style.length);
            return active || style[4] != 0;
        }
        sample[2] = sample[4] = sample[8] = 1;
        sample[5] = Double.NaN;
        if (still) active = false;
        return active;
    }

    static double liftY;
    /** What the next samples report. */
    static final java.util.ArrayDeque<Integer> steps = new java.util.ArrayDeque<>();
    static int gestureStepPointer(long handle, int id, int phase, double x, double y,
            double time, double leading, double trailing, long[] hits, boolean still) {
        Native.still = still;
        if (phase == 2 && still && landsOnLift) style[0] = 0;
        if (phase == 2 && hits.length >= 3) liftY = Double.longBitsToDouble(hits[2]);
        received.add(id + ":" + phase + ":" + (int) y);
        return steps.isEmpty() ? 0 : steps.remove();
    }

    /** The quiet interval that core answers, if it has one. */
    static float[] quiet;
    static boolean quietInterval(long handle, int node, float[] out) {
        if (quiet == null) return false;
        System.arraycopy(quiet, 0, out, 0, 2);
        return true;
    }

    static double gestureNextDeadline(long handle) { return -1; }
    static int[] gestureTakeHaptics(long handle) { return null; }
    /** What the arena reports, one row for each sample that asks. */
    static final java.util.ArrayDeque<String[]> commits = new java.util.ArrayDeque<>();
    static int takes;
    static String[] gestureTakeCommits(long handle) {
        takes++;
        return commits.poll();
    }
    static int liftedRow;
    static boolean gestureReorderLifted(long handle, double time, long[] nodes, double[] values) {
        nodes[0] = nodes[2] = liftedRow;
        values[2] = 200;
        values[3] = 100;
        values[6] = values[8] = 1;
        return liftedRow != 0;
    }
    static double[] gestureReorderSiblingOffsets(long handle, double time) { return siblings; }
}
