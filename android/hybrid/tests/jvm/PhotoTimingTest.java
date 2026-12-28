package exact.android;

import android.animation.ValueAnimator;
import android.content.Context;
import android.os.SystemClock;
import android.view.Choreographer;
import android.view.MotionEvent;
import android.view.View;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.List;
import kotlin.Unit;

// Feeds the motion and gesture sections to the real decoder and controller. The Rust gesture tests
// check the curves. These check which node gets a timing, and when.
final class PhotoTimingTest {
    private static final int CLIP = 1, PHOTO = 2, HANDLE = 3;
    private static final String FIRST = "clocks none", OWN = "-2.0", NONE = "-1.0", EASE = "1.0", SPRING = "5.0";
    private final SceneState scene = new SceneState();
    private final GestureController controller;
    private final int owner;
    private long now = 1000;

    private PhotoTimingTest(int owner) {
        this.owner = owner;
        for (int id = CLIP; id <= HANDLE; id++) {
            var node = new SceneNode(id);
            node.setParentId(id - 1);
            node.setWidth(200);
            node.setHeight(80);
            scene.getNodes().put(id, node);
        }
        scene.getNodes().get(owner).setGestureSpec("photo-transform()");
        scene.getGestureNodeIds().add(owner);
        SystemClock.setUptimeMillisForTest(now);
        ValueAnimator.enabled = true;
        Native.active = false;
        Native.motion = new java.util.ArrayList<>();
        var view = new View(new Context());
        view.setSizeForTest(400, 700);
        controller = new GestureController(view, scene, 1f, 16f,
                (id, kind, data) -> Unit.INSTANCE, (node, scroll) -> Unit.INSTANCE, () -> Unit.INSTANCE);
    }

    private static void expect(String... calls) {
        if (!Native.motion.equals(List.of(calls))) {
            throw new AssertionError("expected " + List.of(calls) + ", got " + Native.motion);
        }
        Native.motion.clear();
    }

    private static String clocks(int node, String... curves) {
        return node + " clocks " + String.join(" ", curves);
    }

    private static String set(int node, int property, double value) { return node + " " + property + " " + value; }

    private void sync() {
        now += 20;
        SystemClock.setUptimeMillisForTest(now);
        controller.syncFromScene();
    }

    /** One row as Rust writes it. Curve 1 is a duration, 5 a spring, -1 a bound `none` and -2 no transition. */
    private void motion(int id, int kind, float x, float zoom, int curve) {
        int flags = curve == -2 ? 0 : curve == -1 ? 32 | 256 | 512 : 1 | 8 | 64;
        var row = ByteBuffer.allocate(200).order(ByteOrder.LITTLE_ENDIAN);
        row.putInt(0x4e544f4d).putInt(1).putInt(id).putInt(kind).putInt(kind == 0 ? 0 : 1).putInt(0);
        row.putFloat(x).putFloat(0).putFloat(zoom).putFloat(zoom).putInt(flags);
        if (curve > 0) timing(row, curve); else row.put(new byte[24]);
        if (curve > 0) timing(row, curve);
        if (curve != -2) row.putFloat(0).putFloat(0);
        if (curve > 0) timing(row, curve);
        if (curve != -2) row.putFloat(0);
        CanvasMotionKt.readMotion(scene, row.flip());
        if (row.hasRemaining()) throw new AssertionError("unread motion");
    }

    private static void timing(ByteBuffer row, int curve) {
        boolean spring = curve == 5;
        row.putInt(curve).putFloat(spring ? 0 : .25f).putFloat(0);
        row.putFloat(spring ? 654 : 0).putFloat(spring ? 41 : 0).putFloat(spring ? 1 : 0);
    }

    private void pose(float x, float zoom) {
        var row = ByteBuffer.allocate(33).order(ByteOrder.LITTLE_ENDIAN);
        row.putInt(1).putInt(owner).put((byte) 3).putFloat(x).putFloat(0).putFloat(zoom);
        row.putFloat(0).putFloat(1).putFloat(0);
        CanvasMotionKt.readGestureStyles(scene, row.flip());
    }

    private void opacity() {
        var box = scene.getNodes().get(owner);
        box.setOpacity(0.5f);
        var row = ByteBuffer.allocate(33).order(ByteOrder.LITTLE_ENDIAN);
        row.putInt(1).putInt(owner).put((byte) 8).putFloat(0).putFloat(0).putFloat(1);
        row.putFloat(0).putFloat(0.5f).putFloat(0);
        CanvasMotionKt.readGestureStyles(scene, row.flip());
        sync();
        // The canvas already applies the paint's opacity to the group.
        expect(owner + " " + FIRST, clocks(owner, OWN, OWN, OWN));
    }

    private void ownGesture() {
        motion(PHOTO, 0, 0, 1, 5);
        pose(12, 2);
        sync();
        String timed = clocks(PHOTO, SPRING, SPRING, SPRING);
        expect(PHOTO + " " + FIRST, set(PHOTO, 0, 12), set(PHOTO, 1, 2), timed, set(PHOTO, 0, 12), set(PHOTO, 1, 2));
        pose(80, 3);
        sync();
        expect(set(PHOTO, 0, 80), set(PHOTO, 1, 3));
        // Only the choice of timing changes, in the middle of the way.
        motion(PHOTO, 0, 0, 1, -1);
        sync();
        expect(clocks(PHOTO, NONE, NONE, NONE), set(PHOTO, 0, 80), set(PHOTO, 1, 3));
        motion(PHOTO, 0, 0, 1, 1);
        pose(0, 1);
        sync();
        expect(clocks(PHOTO, EASE, EASE, EASE), set(PHOTO, 0, 0), set(PHOTO, 1, 1));
        motion(PHOTO, 0, 0, 1, -2);
        sync();
        expect(clocks(PHOTO, OWN, OWN, OWN), set(PHOTO, 0, 0), set(PHOTO, 1, 1));
    }

    private void handle() {
        motion(PHOTO, 0, 12, 2, 5);
        motion(HANDLE, 24, 0, 1, -2);
        sync();
        expect(HANDLE + " " + FIRST, set(HANDLE, 0, 12), set(HANDLE, 1, 2),
                clocks(HANDLE, SPRING, SPRING, SPRING), set(HANDLE, 0, 12), set(HANDLE, 1, 2));
        // Another value with the same timing.
        motion(PHOTO, 0, 40, 2, 5);
        sync();
        expect(set(HANDLE, 0, 40), set(HANDLE, 1, 2));
        motion(PHOTO, 0, 80, 3, -1);
        sync();
        expect(clocks(HANDLE, NONE, NONE, NONE), set(HANDLE, 0, 80), set(HANDLE, 1, 3));
    }

    /** The scene draws the photo at its authored 80, so the sample has only the rest of the way. */
    private void offset() {
        motion(PHOTO, 0, 80, 1, 5);
        motion(HANDLE, 24, 0, 1, -2);
        var tail = ByteBuffer.allocate(37).order(ByteOrder.LITTLE_ENDIAN);
        tail.putInt(0x45585446).put((byte) 0).putInt(0).putInt(1).putInt(PHOTO);
        tail.putFloat(80).putFloat(0).putFloat(0).putFloat(0).putFloat(0);
        scene.getTransforms$main().applyTail(tail.flip(), scene);
        Native.style = new double[] {20, 5, 1, 0, 1, Double.NaN, 0, 0, 1};
        sync();
        var photo = controller.transformFor(PHOTO);
        if (photo.getTx() != -60 || photo.getTy() != 5) {
            throw new AssertionError("photo drawn at " + (80 + photo.getTx()) + ", " + photo.getTy());
        }
    }

    /** The scene moves the box by its percentage, so the sample has only the rest of the way. */
    private void percentage() {
        motion(PHOTO, 0, 0, 1, -2);
        pose(0, 1);
        share(50);
        Native.style = new double[] {0, 3, 1, 0, 1, Double.NaN, 50, 0, 1};
        sync();
        String set = set(PHOTO, 0, 0) + " 50.0% 0.0% of 200.0 80.0";
        expect(PHOTO + " " + FIRST, set, set(PHOTO, 1, 1), clocks(PHOTO, OWN, OWN, OWN), set, set(PHOTO, 1, 1));
        drawn(100, 3);
        Native.style[0] = 40;
        touch(MotionEvent.ACTION_DOWN);
        sync();
        drawn(140, 3);
        Native.style[0] = 0;
        touch(MotionEvent.ACTION_UP);
        sync();
        drawn(100, 3);
        // On the way from 50% to nothing, the scene has no translation any more.
        share(0);
        pose(0, 1);
        Native.style[6] = 25;
        sync();
        drawn(50, 3);
    }

    private void share(float percent) {
        var tail = ByteBuffer.allocate(37).order(ByteOrder.LITTLE_ENDIAN);
        tail.putInt(0x45585446).put((byte) 0).putInt(0).putInt(1).putInt(PHOTO);
        tail.putFloat(0).putFloat(0).putFloat(percent).putFloat(0).putFloat(0);
        scene.getTransforms$main().applyTail(tail.flip(), scene);
    }

    private void drawn(float x, float y) {
        var node = scene.getNodes().get(PHOTO);
        var rest = controller.transformFor(PHOTO);
        float left = scene.getTransforms$main().dx(node) + rest.getTx();
        float top = scene.getTransforms$main().dy(node) + rest.getTy();
        if (left != x || top != y) throw new AssertionError("box drawn at " + left + ", " + top + ", not " + x + ", " + y);
    }

    /** Keyframes leave a value without a transition on the spring. Only the app's `none` moves it at once. */
    private static void keyframes() {
        for (int none : new int[] {0, 512}) {
            double[] rows = CanvasMotionKt.clocks(new CanvasMotion(0, 0, 0, 0, 0, 1, null, null, null, 0, 0,
                    16 | 32 | 256 | none, null, 0, 1, "fade 1s"));
            for (int at = 0; at < 21; at += 7) {
                if (rows[at] != (none == 0 ? -2 : -1)) throw new AssertionError("curve " + rows[at] + " for " + none);
            }
        }
    }

    /** The choice of the system reaches a hold, its release and each frame. */
    private void systemAnimations() {
        motion(PHOTO, 0, 0, 1, 5);
        pose(12, 2);
        // The choice also reaches a value that the app writes before any touch.
        for (boolean enabled : new boolean[] {false, true}) {
            ValueAnimator.enabled = enabled;
            pose(enabled ? 12 : 40, 2);
            sync();
            if (Native.observedStill == enabled) throw new AssertionError("the value moved with still " + enabled);
        }
        Native.active = true;
        sync();
        touch(MotionEvent.ACTION_DOWN);
        still(false);
        ValueAnimator.enabled = false;
        touch(MotionEvent.ACTION_UP);
        still(true);
        ValueAnimator.enabled = true;
        pose(80, 3);
        sync();
        Native.active = true;
        Choreographer.tick();
        still(false);
        ValueAnimator.enabled = false;
        Choreographer.tick();
        still(true);
        if (Choreographer.hasPending()) throw new AssertionError("the clock did not stop");
    }

    private static void still(boolean expected) {
        if (Native.still != expected) throw new AssertionError("expected still " + expected);
    }

    private void touch(int action) {
        now += 20;
        SystemClock.setUptimeMillisForTest(now);
        var event = MotionEvent.obtain(1000, now, action, 12, 44, 0);
        controller.onTouchEvent(event, new int[] {PHOTO}, 0);
        event.recycle();
    }

    static void run() {
        long start = SystemClock.uptimeMillis();
        try {
            new PhotoTimingTest(PHOTO).opacity();
            new PhotoTimingTest(PHOTO).ownGesture();
            new PhotoTimingTest(HANDLE).handle();
            new PhotoTimingTest(HANDLE).offset();
            new PhotoTimingTest(PHOTO).percentage();
            Native.style = null;
            keyframes();
            new PhotoTimingTest(PHOTO).systemAnimations();
        } finally {
            Native.motion = null;
            Native.style = null;
            Native.active = Native.still = false;
            ValueAnimator.enabled = true;
            SystemClock.setUptimeMillisForTest(start);
        }
    }
}
