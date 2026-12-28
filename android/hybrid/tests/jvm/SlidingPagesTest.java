package exact.android;

import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.graphics.RenderNode;
import android.os.SystemClock;
import android.view.MotionEvent;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Base64;
import java.util.List;
import kotlin.Unit;
import static exact.android.CanvasPredictiveBackKt.*;
import static exact.android.SceneKt.*;
import static exact.android.SceneMetadataKt.ENTRIES_TAIL_MAGIC;

// What the production canvas draws while a page opens or closes without a finger. One dp is one pixel.
final class SlidingPagesTest {
    private static final int RED = 0xffff0000;
    private static final int GREEN = 0xff00ff00;
    private static final int BLUE = 0xff0000ff;
    private static final int YELLOW = 0xffffff00;
    private final SceneState scene = new SceneState();
    private final ExactCanvasView canvas;
    private int now = 1000;
    private final List<Integer> heard = new ArrayList<>();
    private final List<Integer> pressed = new ArrayList<>();
    private final Context context = new Context();

    private final int width;
    private final int direction;
    /** How far the pages stand from the edge of their outlet. */
    private int inset;

    /** The element that the third page grows out of, or 0. */
    private int source = 0;

    /** Whether the third page says how it comes in and goes away. */
    private boolean plays;

    /** The box that is scrolled 100 down, or 0. */
    private int scrolls;

    /** Give the thumbnail its name after the closing page has been recorded. */
    private boolean returnsName;

    private SlidingPagesTest() {
        this(0, 400, 0);
    }

    /** A red page (2). A green one (3) opens over it. */
    private SlidingPagesTest(int left, int width, int direction) {
        this.width = width;
        this.direction = direction;
        node(1, 0).setChildren(new int[]{2});
        scene.getNodes().get(1).setX(left);
        page(2, RED);
        scene.setRoots(new int[]{1});
        context.getResources().getDisplayMetrics().density = 1;
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(1, null, null),
                new ImageStore(), new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> {
                    pressed.add(id);
                    return Unit.INSTANCE;
                }, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> {
                    if (kind == 0) pressed.add(id);
                    else heard.add(kind);
                    return Unit.INSTANCE;
                }, () -> Unit.INSTANCE);
        canvas.setSizeForTest(400, 700);
        SystemClock.setUptimeMillisForTest(now);
        change(new int[0], 2);
    }

    private SceneNode node(int id, int parent) {
        var node = new SceneNode(id);
        node.setParentId(parent);
        node.setKind(KIND_BOX);
        node.setWidth(width);
        node.setHeight(700);
        scene.getNodes().put(id, node);
        return node;
    }

    private void page(int id, int color) {
        node(id, 1).setChildren(new int[]{id * 10});
        scene.getNodes().get(id).setX(inset);
        var card = node(id * 10, id);
        card.setHeight(100);
        card.setBgColor(color);
    }

    /** Give an element a layout transition of so many seconds. */
    private void timed(int id, float seconds) {
        var buf = ByteBuffer.allocate(24).order(ByteOrder.LITTLE_ENDIAN);
        buf.putInt(1).putFloat(seconds).putFloat(0).putFloat(0).putFloat(0).putFloat(0).flip();
        scene.getLayoutMotion$main().read(scene.getNodes().get(id), buf, true);
    }

    /** The name that a shared element has. Another element with the same name flies out of it. */
    private void name(int id, String name) {
        var buf = ByteBuffer.allocate(64).order(ByteOrder.LITTLE_ENDIAN);
        if (name == null) buf.put((byte) 0);
        else buf.put((byte) 0x26).putInt(name.length()).put(name.getBytes());
        buf.flip();
        scene.getShared$main().read(scene, scene.getNodes().get(id), buf);
    }

    /** Show the last of these pages over the others. */
    private void change(int[] removed, int... pages) {
        change(false, removed, pages);
    }

    /** `still` is what `motion(transition="none")` adds. */
    private void change(boolean still, int[] removed, int... pages) {
        for (int id : pages) scene.getNodes().get(id).setFlags(direction | (id == pages[pages.length - 1] ? 0 : FLAG_COVERED));
        if (scrolls != 0) {
            var port = scene.getNodes().get(scrolls);
            port.setFlags(port.getFlags() | FLAG_SCROLLS);
            port.setScrollY(100);
        }
        var buf = ByteBuffer.allocate(512).order(ByteOrder.LITTLE_ENDIAN);
        buf.putLong(now).putInt(0).put((byte) 0).putInt(1).putInt(1).putInt(removed.length);
        for (int id : removed) buf.putInt(id);
        buf.putInt(0).putInt(returnsName ? 2 : 1).putInt(1).put((byte) MASK_CHILDREN).putInt(pages.length);
        for (int id : pages) buf.putInt(id);
        if (returnsName) {
            buf.putInt(21).put((byte) MASK_META_STR);
            for (int i = 0; i < 4; i++) buf.putInt(0);
            buf.put((byte) 0x26).putInt(7).put("picture".getBytes()).put((byte) 0);
        }
        for (int i = 0; i < 4; i++) buf.putInt(0);
        buf.putInt(ENTRIES_TAIL_MAGIC).putInt(pages.length);
        for (int i = 0; i < pages.length; i++) {
            buf.putLong(pages[i]).putInt(pages[i]).putInt(1).putFloat(0).putFloat(0).putInt(i).putInt(0);
            int back = pages.length == 1 ? 0 : i == pages.length - 1 ? 8 : i == pages.length - 2 ? 16 : 0;
            buf.put((byte) 0).put((byte) 0).put((byte) (1 | back)).put((byte) 0);
        }
        if (source != 0) buf.putInt(0x5A535243).putInt(1).putInt(3).putInt(source);
        if (plays) {
            byte[] wire = Base64.getEncoder().encode("lean".getBytes());
            buf.putInt(0x4F4D4750).putInt(1).putInt(3);
            for (int part = 0; part < 2; part++) buf.putFloat(200).putInt(wire.length).put(wire);
        }
        if (still) buf.putInt(0x45584D54);
        scene.applyDelta(Arrays.copyOf(buf.array(), buf.position()));
        canvas.onSceneUpdated();
        onPredictiveBackSceneUpdated(canvas, false);
    }

    private void open() {
        page(3, GREEN);
        change(new int[0], 2, 3);
    }

    /** Move a name to a new element further down the page. */
    private void card(int page, String name) {
        name(page * 10, null);
        node(page * 10 + 1, page).setY(300);
        scene.getNodes().get(page * 10 + 1).setBgColor(GREEN);
        scene.getNodes().get(page).setChildren(new int[]{page * 10, page * 10 + 1});
        name(page * 10 + 1, name);
    }

    private boolean flies() {
        return scene.getShared$main().getFlying();
    }

    private boolean slides() {
        return canvas.getPredictiveBack$main().getSliding();
    }

    private void close() {
        change(new int[]{3, 30}, 2);
    }

    /** What is drawn so many milliseconds later. */
    private Canvas after(int later) {
        now += later;
        SystemClock.setUptimeMillisForTest(now);
        var frame = canvas.frameForTest;
        canvas.frameForTest = null;
        if (frame != null) frame.run();
        var draw = new Canvas();
        canvas.draw(draw);
        return draw;
    }

    private static List<RenderNode> pictures(Canvas canvas, String label) {
        return canvas.drawn.keySet().stream().filter(node -> node.label.equals(label)).toList();
    }

    private static boolean shows(Canvas canvas, int color) {
        return canvas.ops.stream().anyMatch(op -> op.color == color)
            || canvas.drawn.keySet().stream().anyMatch(node -> shows(node.recorded, color));
    }

    /** The opacity of the layer that the page beneath has, or 255 without one. */
    private static int layer(Canvas canvas) {
        return canvas.ops.stream().filter(op -> op.op.equals("saveLayerAlpha")).mapToInt(op -> op.alpha).findFirst().orElse(255);
    }

    /** From where to where a picture shows across the window. */
    private static List<Float> across(Canvas canvas, RenderNode picture) {
        var saved = new ArrayList<float[]>();
        // The origin, the clip and the scale.
        float[] now = {0, 0, 400, 1};
        for (var op : canvas.ops.subList(0, canvas.drawn.get(picture))) {
            if (op.op.startsWith("save")) saved.add(now.clone());
            else if (op.op.equals("restore")) {
                now = saved.get(op.alpha - 1);
                saved.subList(op.alpha - 1, saved.size()).clear();
            } else if (op.op.equals("translate")) now[0] += op.l * now[3];
            else if (op.op.equals("scale")) {
                now[0] += op.r * (1 - op.l) * now[3];
                now[3] *= op.l;
            } else if (op.op.startsWith("clip")) {
                now[1] = Math.max(now[1], now[0] + op.l * now[3]);
                now[2] = Math.min(now[2], now[0] + op.r * now[3]);
            }
        }
        float left = now[0] + picture.x * now[3];
        return List.of(Math.max(now[1], left), Math.min(now[2], left + picture.getWidth() * now[3]));
    }

    private static void same(Object expected, Object actual, String why) {
        if (!expected.equals(actual)) throw new AssertionError(why + ": expected " + expected + ", got " + actual);
    }

    private void rests(int color, String why) {
        var draw = after(300);
        same(List.of(true, false), List.of(shows(draw, color), shows(draw, color == RED ? GREEN : RED)), why);
        same(0, pictures(draw, "pb-exit").size() + pictures(draw, "page-leaving").size(), why + ", with no picture");
        same(true, canvas.frameForTest == null, why + ", and asks for no frame");
    }

    private static void opens() {
        var trial = new SlidingPagesTest();
        trial.open();
        var draw = trial.after(0);
        same(true, shows(draw, RED), "the old page shows first");
        same(false, shows(draw, GREEN), "the new page does not");
        draw = trial.after(60);
        same(true, shows(draw, RED) && layer(draw) > 0 && layer(draw) < 255, "the old page fades out");
        draw = trial.after(140);
        same(false, shows(draw, RED), "the old page is gone");
        same(true, pictures(draw, "pb-exit").get(0).alpha > 0.4f, "the new page fades in");
        trial.rests(GREEN, "the new page is in place");
    }

    private static void closes() {
        var trial = new SlidingPagesTest();
        trial.open();
        trial.rests(GREEN, "open");
        trial.close();
        var draw = trial.after(0);
        var picture = pictures(draw, "page-leaving").get(0);
        same(true, shows(picture.recorded, GREEN), "the picture holds the page");
        same(List.of(1f, 0f), List.of(picture.alpha, picture.x + 0f), "as it was");
        same(false, shows(draw, RED), "the page beneath waits");
        draw = trial.after(60);
        same(picture, pictures(draw, "page-leaving").get(0), "one picture for all frames");
        same(true, picture.alpha < 0.5f && picture.x > 5, "it goes");
        draw = trial.after(140);
        same(0, pictures(draw, "page-leaving").size(), "it is gone");
        same(true, shows(draw, RED) && layer(draw) > 100, "the page beneath fades in");
        trial.rests(RED, "the page beneath is in place");
    }

    /** The page is drawn as its keyframes say, live while it opens and as a picture while it closes. */
    private static void playsKeyframes() {
        // 10 px across, 20 down and a quarter of the height, half as wide, twice as high, turned.
        PageKeyframesNative.LOOKS.put("lean", new double[][]{{10, 20, 0, 25, 0.5, 2, 30, 0.5}});
        var trial = new SlidingPagesTest();
        trial.plays = true;
        trial.open();
        var draw = trial.after(100);
        same(true, shows(draw, RED) && shows(draw, GREEN) && layer(draw) == 255, "both pages show, the old one as it was");
        var page = pictures(draw, "pb-exit").get(0);
        same(0.5f, page.alpha, "the new page is half there");
        var placed = draw.ops.subList(0, draw.drawn.get(page)).stream()
            .filter(op -> List.of("translate", "rotate", "scale").contains(op.op) && (op.l != 0 || op.t != 0))
            .map(op -> op.op + " " + op.l + " " + op.t).toList();
        same(List.of("translate 10.0 195.0", "rotate 30.0 200.0", "scale 0.5 2.0"), placed, "where its keyframes have it");
        trial.rests(GREEN, "the new page is in place");
        trial.close();
        draw = trial.after(100);
        var picture = pictures(draw, "page-leaving").get(0);
        same(List.of(10f, 195f, 0.5f, 2f, 30f, 0.5f),
            List.of(picture.x, picture.y, picture.scaleX, picture.scaleY, picture.rotation, picture.alpha), "the old page goes the same way");
        same(true, shows(draw, RED) && layer(draw) == 255, "over the page beneath");
        trial.rests(RED, "the page beneath is in place");
    }

    /** How a page looks that has gone down this part of its height. */
    private static double[] look(double part, double opacity) {
        return new double[]{0, 0, 0, part * 100, 1, 1, 0, opacity};
    }

    /** A field on the page beneath shows once the page that sinks has left its place. */
    private static void uncoversAField() {
        var looks = new double[21][];
        for (int at = 0; at <= 20; at++) looks[at] = look(at / 20.0, 1);
        PageKeyframesNative.LOOKS.put("lean", looks);
        var trial = new SlidingPagesTest();
        trial.plays = true;
        trial.view(2, KIND_FIELD);
        trial.open();
        trial.rests(GREEN, "the new page is in place");
        trial.close();
        for (float[] seen : new float[][]{{0, 0}, {50, 0}, {50, 1}, {50, 1}}) {
            trial.after((int) seen[0]);
            same(seen[1], uncovered(trial.canvas, 22), "the field while its page is uncovered");
        }
        trial.rests(RED, "the page beneath is in place");
        same(1f, uncovered(trial.canvas, 22), "the field at rest");
    }

    /** Each view shows once the page that sinks has left the place where it is seen. */
    private static void uncoversAViewWhereItIsSeen() {
        var looks = new double[21][];
        for (int at = 0; at <= 20; at++) looks[at] = look(at / 20.0, 1);
        PageKeyframesNative.LOOKS.put("lean", looks);
        // The view is laid out 200 down. The upper page is 35 further down every 10 ms.
        for (String way : List.of("page scrolled", "box scrolled", "moved")) {
            var trial = new SlidingPagesTest();
            trial.plays = true;
            trial.view(2, KIND_VIDEO);
            int above = 200;
            if (way.endsWith("scrolled")) {
                int port = way.startsWith("page") ? 2 : 20;
                if (port == 20) {
                    trial.scene.getNodes().get(2).setChildren(new int[]{20});
                    trial.scene.getNodes().get(20).setHeight(700);
                    trial.scene.getNodes().get(20).setChildren(new int[]{22});
                    trial.scene.getNodes().get(22).setParentId(20);
                }
                trial.scrolls = port;
                above = 100;
            } else {
                above = 120;
                var turn = ByteBuffer.allocate(64).order(ByteOrder.LITTLE_ENDIAN);
                turn.putInt(0x45585446).put((byte) 3).putInt(0).putInt(1).putInt(22);
                turn.putFloat(0).putFloat(-80).putFloat(0).putFloat(0).putFloat(0).putFloat(0).flip();
                trial.scene.getTransforms$main().applyTail(turn, trial.scene);
            }
            trial.open();
            trial.rests(GREEN, "open");
            trial.close();
            int bottom = above + 100;
            for (int ms = 10; ms <= 180; ms += 10) {
                trial.after(10);
                float top = ms * 3.5f;
                same(top >= bottom ? 1f : 0f, uncovered(trial.canvas, 22), way + " after " + ms + " ms");
            }
        }
    }

    /** A page with a view stays in place. Where its keyframes do not fade it, the old page fades as it does without blocks. */
    private static void fadesOverAViewWithoutMoving() {
        PageKeyframesNative.LOOKS.put("lean", new double[][]{look(1, 1), look(0.5, 1), look(0, 1)});
        for (int page : new int[]{2, 3}) {
            var trial = new SlidingPagesTest();
            trial.plays = true;
            if (page == 2) trial.view(2, KIND_FIELD);
            trial.page(3, GREEN);
            if (page == 3) trial.view(3, KIND_FIELD);
            trial.change(new int[0], 2, 3);
            var why = "a view on page " + page;
            var picture = trial.goesOver(GREEN, "opens, " + why);
            trial.after(60);
            same(List.of(true, 0f), List.of(picture.alpha > 0 && picture.alpha < 1, picture.x + 0f), "on its way, " + why + ": " + picture.alpha);
            trial.rests(GREEN, "open, " + why);
        }
    }

    /** A page that fades under a finger, because its picture goes to the page beneath, fades on from there. */
    private static void fadesOnAfterTheSwipe() {
        PageKeyframesNative.LOOKS.put("lean", new double[][]{look(0, 1), look(0.5, 1)});
        var trial = withASharedElement();
        trial.flown(1);
        trial.restsWithPicture(true, "open");
        trial.plays = true;
        trial.change(new int[0], 2, 3);
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        onPredictiveBackProgressed(trial.canvas, 0.5f, 0, 0);
        float held = pictures(trial.after(0), "pb-exit").get(0).alpha;
        same(0.125f, held, "the page fades with the finger");
        LayoutNative.part = 0;
        long token = onPredictiveBackInvoked(trial.canvas);
        trial.closePicture();
        onPredictiveBackCommitSettled(trial.canvas, token, false);
        for (int ms : new int[]{0, 10, 50}) {
            float alpha = pictures(trial.after(ms), "pb-exit").get(0).alpha;
            same(true, ms == 0 ? alpha == held : alpha > 0 && alpha < held, "it fades on after " + ms + " ms, from " + held + " to " + alpha);
            held = alpha;
        }
        trial.flown(1);
        trial.restsWithPicture(false, "closed");
    }

    /** A page that a swipe let go while it could not be seen shows again if its keyframes say so. */
    private static void showsAgainAfterTheSwipe() {
        for (boolean seen : new boolean[]{true, false}) {
            var looks = new double[21][];
            for (int at = 0; at <= 20; at++) looks[at] = look(0, at > 10 || seen && at == 0 ? 1 : 0);
            PageKeyframesNative.LOOKS.put("lean", looks);
            var trial = new SlidingPagesTest();
            trial.plays = true;
            trial.open();
            trial.rests(GREEN, "open");
            onPredictiveBackStarted(trial.canvas, 0, 0, false);
            trial.after(0);
            onPredictiveBackProgressed(trial.canvas, 0.4f, 0, 0);
            same(false, shows(trial.after(16), GREEN), "the finger holds a page that cannot be seen");
            long token = onPredictiveBackInvoked(trial.canvas);
            trial.close();
            onPredictiveBackCommitSettled(trial.canvas, token, false);
            var draw = trial.after(60);
            same(true, shows(draw, GREEN) && shows(draw, RED), "the page shows again, seen before: " + seen);
            trial.rests(RED, "closed");
        }
    }

    private static void turnsRoundOnTheWay() {
        var trial = new SlidingPagesTest();
        trial.open();
        trial.after(100);
        trial.close();
        same(1, pictures(trial.after(0), "page-leaving").size(), "a page that closes while it opens");
        trial.after(100);
        trial.open();
        same(0, pictures(trial.after(0), "page-leaving").size(), "a page that opens while one closes");
        same(1, pictures(trial.after(120), "pb-exit").size(), "and slides in");
        trial.rests(GREEN, "after both");
    }

    /** A Back without a swipe: on API 33 and lower it has no start, and a key names no edge. Nothing of the page moves until its change arrives. */
    private static void waitsForTheChange() {
        for (int edge : new int[]{-1, 2}) {
            var trial = new SlidingPagesTest();
            trial.open();
            trial.rests(GREEN, "open");
            if (edge >= 0) onPredictiveBackStarted(trial.canvas, edge, 0, false);
            long token = onPredictiveBackInvoked(trial.canvas);
            same(edge < 0 ? -1L : 3L, lastPredictiveBackExpectedVisit(trial.canvas), "the page that Back closes");
            trial.rests(GREEN, "pressed");
            trial.close();
            onPredictiveBackCommitSettled(trial.canvas, token, false);
            same(1, pictures(trial.after(0), "page-leaving").size(), "Back slides");
            trial.rests(RED, "closed");
        }
    }

    /** A video in the page keeps the page still, and Back takes the finger all the same. A Back button has no swipe. */
    private static void takesTheFinger() {
        for (String way : List.of("a swipe", "a swipe in a page with a video", "a button")) {
            boolean video = way.endsWith("video");
            var trial = new SlidingPagesTest();
            trial.open();
            trial.rests(GREEN, "open");
            trial.scene.getNodes().get(30).setHearsPointer$main(true);
            trial.canvas.setVideoAncestorCheck(id -> video && id == 3);
            var down = MotionEvent.obtain(1, 1, MotionEvent.ACTION_DOWN, 50, 50, 0);
            same(true, trial.canvas.onTouchEvent(down), "a finger on the page");
            if (way.equals("a button")) onPredictiveBackInvoked(trial.canvas);
            else {
                onPredictiveBackStarted(trial.canvas, 0, 0, false);
                same(!video, trial.canvas.getPredictiveBack$main().isActive(), "the page follows the finger");
            }
            // pointerdown and pointercancel in scene/tables/scene.json.
            same(List.of(25, 69), trial.heard, way + " goes back during a hold");
            cancelPredictiveBackImmediate(trial.canvas, true);
        }
    }

    private static void goesAtOnce() {
        var trial = new SlidingPagesTest();
        ValueAnimator.enabled = false;
        trial.open();
        trial.rests(GREEN, "opens with animations off");
        trial.close();
        trial.rests(RED, "closes with animations off");
        ValueAnimator.enabled = true;

        trial = new SlidingPagesTest();
        trial.canvas.setWindowVisibilityForTest(4);
        trial.open();
        trial.close();
        trial.canvas.setWindowVisibilityForTest(0);
        same(false, trial.canvas.getPredictiveBack$main().isActive(), "out of sight");

        // A finger ends the slide, and touches the page where it rests.
        trial = new SlidingPagesTest();
        trial.open();
        trial.after(100);
        cancelPredictiveBackImmediate(trial.canvas, false);
        trial.rests(GREEN, "interrupted");
    }

    /** `motion(transition="none")` cuts, and holds only for its own change. */
    private static void goesAtOnceWhenAsked() {
        var trial = new SlidingPagesTest();
        trial.page(3, GREEN);
        trial.change(true, new int[0], 2, 3);
        same(false, trial.slides(), "opens without a transition");
        trial.change(true, new int[]{3, 30}, 2);
        same(false, trial.slides(), "closes without a transition");
        trial.open();
        same(true, trial.slides(), "the next page slides");
    }

    /** A page beside a rail does not cover it on its way. */
    private static void staysInItsOutlet() {
        for (int direction : new int[]{0, FLAG_LAYOUT_RTL}) {
            var trial = new SlidingPagesTest(80, 240, direction);
            trial.open();
            trial.keepsWithin(trial.after(120), "pb-exit", "opens");
            trial.rests(GREEN, "open beside a rail");
            trial.close();
            trial.keepsWithin(trial.after(60), "page-leaving", "closes");
        }
    }

    private void keepsWithin(Canvas canvas, String label, String why) {
        var seen = across(canvas, pictures(canvas, label).get(0));
        boolean moves = seen.get(1) - seen.get(0) < 240;
        same(List.of(true, true, true), List.of(moves, seen.get(0) >= 80, seen.get(1) <= 320), why + " from and to " + seen);
    }

    /** A page beside a rail, in an outlet of its own or in one that also holds the rail. The page above has no colour. */
    private static SlidingPagesTest besideARail(boolean shared) {
        var trial = new SlidingPagesTest(shared ? 0 : 80, 240, 0);
        trial.scene.getNodes().get(1).setBgColor(BLUE);
        if (shared) {
            trial.scene.getNodes().get(1).setWidth(400);
            trial.inset = 80;
            trial.scene.getNodes().get(2).setX(80);
        }
        return trial;
    }

    /** A swipe moves a page beside a rail only inside its own box, and one that is cancelled or refused leaves it in place. */
    private static void swipesBesideARail() {
        for (boolean shared : new boolean[]{false, true}) for (int edge : new int[]{0, 1}) {
            for (String end : List.of("cancelled", "refused", "closed")) {
                var why = end + (shared ? " in one outlet with the rail" : "") + " from edge " + edge;
                var trial = besideARail(shared);
                trial.open();
                trial.rests(GREEN, "open");
                onPredictiveBackStarted(trial.canvas, edge, 0, false);
                onPredictiveBackProgressed(trial.canvas, 0.5f, edge, 0);
                var draw = trial.after(0);
                trial.keepsWithin(draw, "pb-exit", "swipes, " + why);
                same(List.of(true, true), List.of(shows(draw, GREEN), shows(draw, RED)), "both pages show, " + why);
                if (end.equals("cancelled")) onPredictiveBackCancelled(trial.canvas);
                else {
                    long token = onPredictiveBackInvoked(trial.canvas);
                    if (end.equals("closed")) trial.close();
                    onPredictiveBackCommitSettled(trial.canvas, token, false);
                }
                trial.keepsWithin(trial.after(40), "pb-exit", "goes on, " + why);
                trial.rests(end.equals("closed") ? RED : GREEN, why);
            }
        }
    }

    /** The picture of a page goes over the next one without covering a rail in the same outlet. */
    private static void goesOverBesideARail() {
        var trial = besideARail(true);
        trial.page(3, GREEN);
        trial.view(3, KIND_FIELD);
        trial.change(new int[0], 2, 3);
        trial.keepsWithin(trial.after(60), "page-leaving", "opens");
        trial.rests(GREEN, "open");
        trial.change(new int[]{3, 30, 32}, 2);
        trial.keepsWithin(trial.after(60), "page-leaving", "closes");
        trial.rests(RED, "closed");
    }

    /** Both pages fade over what they stand on. Neither shows behind the other. */
    private static void fadesOverTheOutlet() {
        for (int color : new int[]{0, GREEN}) {
            var trial = new SlidingPagesTest();
            trial.scene.getNodes().get(1).setBgColor(BLUE);
            trial.scene.getNodes().get(2).setBgColor(RED);
            trial.page(3, GREEN);
            trial.scene.getNodes().get(3).setBgColor(color);
            trial.change(new int[0], 2, 3);
            same(List.of(true, false), trial.behind(150), "opens");
            trial.rests(GREEN, "open");
            trial.close();
            same(List.of(true, false), trial.behind(0), "closes");
            same(List.of(true, false), trial.behind(60), "fades");
            trial.rests(RED, "closed");
        }
    }

    /** Whether the outlet shows, and whether the page beneath does. */
    private List<Boolean> behind(int later) {
        var draw = after(later);
        return List.of(shows(draw, BLUE), shows(draw, RED));
    }

    /** The picture of a page has neither its turn nor its place, and a page without a size has no picture. */
    private static void goesAtOnceWhenItIsNotInPlace() {
        for (float[] at : new float[][]{{8, 0}, {0, 45}}) {
            var trial = new SlidingPagesTest();
            trial.open();
            trial.rests(GREEN, "open");
            var turn = ByteBuffer.allocate(64).order(ByteOrder.LITTLE_ENDIAN);
            turn.putInt(0x45585446).put((byte) 3).putInt(0).putInt(1).putInt(3);
            turn.putFloat(at[0]).putFloat(0).putFloat(0).putFloat(0).putFloat(0).putFloat(at[1]).flip();
            trial.scene.getTransforms$main().applyTail(turn, trial.scene);
            trial.close();
            same(false, trial.slides(), "moved by " + at[0] + " and turned by " + at[1]);
            trial.rests(RED, "closed");
        }
        var lower = new SlidingPagesTest();
        lower.open();
        lower.rests(GREEN, "open");
        lower.scene.getNodes().get(3).setY(48);
        lower.close();
        same(false, lower.slides(), "lower than the page beneath");
        for (double width : new double[]{0, 5000}) {
            var trial = new SlidingPagesTest();
            trial.open();
            trial.rests(GREEN, "open");
            trial.scene.getNodes().get(3).setLayoutSample$main(new double[]{0, 0, width, 700});
            trial.close();
            same(false, trial.slides(), "shown " + width + " wide");
        }
    }

    /** The host calls this instead of showing a change that it could not apply. */
    private static void forgetsAPageWhoseChangeFailed() {
        var trial = new SlidingPagesTest();
        trial.open();
        trial.rests(GREEN, "open");
        keepLeavingPage(trial.canvas, new int[]{3, 30});
        cancelPredictiveBackImmediate(trial.canvas, false);
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        same(0, pictures(trial.after(0), "page-leaving").size(), "a swipe after a failed change");
        cancelPredictiveBackImmediate(trial.canvas, true);
        trial.scene.getNodes().remove(3);
        trial.scene.getNodes().remove(30);
        trial.change(new int[0], 2);
        same(false, trial.slides(), "the scene that replaces a failed change");
    }

    /** Nothing draws while it cannot be seen. */
    private static void drawsOnePageAtATime() {
        var trial = new SlidingPagesTest();
        trial.open();
        same(0, pictures(trial.after(0), "pb-exit").size(), "the new page waits");
        same(255, layer(trial.after(140)), "no layer for the old page");
        trial.rests(GREEN, "open");
        trial.close();
        same(255, layer(trial.after(0)), "no layer for the page beneath");
    }

    /** A picture that both pages show, small at the bottom of the red page and large at the top of the yellow one. */
    private static SlidingPagesTest withASharedElement() {
        LayoutNative.part = 0;
        var trial = new SlidingPagesTest();
        trial.scene.getShared$main().setView(trial.canvas);
        trial.picture(2, 500, 100, 80);
        trial.change(new int[0], 2);
        trial.openPicture();
        return trial;
    }

    private void openPicture() {
        page(3, YELLOW);
        scene.getNodes().get(30).setY(300);
        picture(3, 0, 400, 200);
        change(new int[0], 2, 3);
    }

    private void closePicture() {
        change(new int[]{3, 30, 31}, 2);
    }

    private void picture(int page, float y, float width, float height) {
        var box = node(page * 10 + 1, page);
        box.setY(y);
        box.setWidth(width);
        box.setHeight(height);
        box.setBgColor(GREEN);
        scene.getNodes().get(page).setChildren(new int[]{page * 10, page * 10 + 1});
        name(page * 10 + 1, "picture");
    }

    /** The picture is so far along to its new place. */
    private void flown(double part) {
        LayoutNative.part = part;
        scene.getLayoutMotion$main().doFrame(0);
    }

    /** The boxes in the air: their top, width and height. */
    private List<List<Float>> air() {
        var boxes = new ArrayList<List<Float>>();
        var draw = new Canvas();
        scene.getShared$main().draw(scene, draw, 1f, (node, width, height) -> {
            float top = 0, scale = 1;
            for (var op : draw.ops) {
                if (op.op.equals("save")) {
                    top = 0;
                    scale = 1;
                } else if (op.op.equals("translate")) top += op.t;
                else if (op.op.equals("scale")) scale *= op.l;
            }
            boxes.add(List.of(top, width * scale, height * scale));
            return Unit.INSTANCE;
        });
        return boxes;
    }

    /** How often a colour is drawn, also in the pictures of the pages. */
    private static long copies(Canvas canvas, int color) {
        return canvas.ops.stream().filter(op -> op.color == color).count()
            + canvas.drawn.keySet().stream().mapToLong(node -> copies(node.recorded, color)).sum();
    }

    /** Draw a frame with one copy of the picture and these pages. */
    private Canvas frame(int later, boolean red, boolean yellow, String why) {
        var draw = after(later);
        same(List.of(1L, red, yellow), List.of(copies(draw, GREEN), shows(draw, RED), shows(draw, YELLOW)), why);
        return draw;
    }

    private void restsWithPicture(boolean open, String why) {
        var draw = frame(300, !open, open, why);
        same(0, pictures(draw, "pb-exit").size() + pictures(draw, "page-leaving").size(), why + ", with no picture of a page");
        same(List.of(true, false), List.of(air().isEmpty(), flies()), why + ", and the element is in its place");
    }

    /** Without a finger, the pages fade one after the other while the picture flies above them. */
    private static void fadesUnderASharedElement() {
        var trial = withASharedElement();
        same(List.of(true, true), List.of(trial.flies(), trial.slides()), "opens");
        trial.frame(0, true, false, "the red page first");
        same(List.of(List.of(500f, 100f, 80f)), trial.air(), "from its place there");
        trial.flown(0.5);
        trial.frame(60, true, false, "fades");
        same(List.of(List.of(250f, 250f, 140f)), trial.air(), "half way");
        // It waits above the page for that to come into view.
        trial.flown(1);
        trial.frame(140, false, true, "comes into view");
        same(List.of(List.of(0f, 400f, 200f)), trial.air(), "waits");
        trial.restsWithPicture(true, "open");

        LayoutNative.part = 0;
        trial.closePicture();
        same(List.of(true, true), List.of(trial.flies(), trial.slides()), "closes");
        var draw = trial.frame(0, false, true, "the yellow page first");
        same(0L, copies(pictures(draw, "page-leaving").get(0).recorded, GREEN), "its picture has none of the element");
        trial.flown(1);
        trial.frame(200, true, false, "the red page comes into view");
        trial.restsWithPicture(false, "closed");
    }

    /** The picture is as far on its way as the finger, and the page fades as far. */
    private static void followsTheFinger() {
        // The page is 7/8 of its way when the finger is half way.
        var half = List.of(List.of(437.5f, 137.5f, 95f));
        for (var end : List.of("cancelled", "refused", "closed")) {
            var trial = withASharedElement();
            trial.flown(1);
            trial.restsWithPicture(true, "open");
            onPredictiveBackStarted(trial.canvas, 0, 0, false);
            same(List.of(List.of(0f, 400f, 200f)), trial.air(), "starts from its place");
            onPredictiveBackProgressed(trial.canvas, 0.5f, 0, 0);
            var draw = trial.frame(0, true, true, "under the finger");
            same(half, trial.air(), "under the finger");
            same(0.125f, pictures(draw, "pb-exit").get(0).alpha, "the page fades");
            // A change of something else leaves both where they are.
            trial.change(new int[0], 2, 3);
            trial.frame(0, true, true, "after a change");
            same(half, trial.air(), "after a change");
            LayoutNative.part = 0;
            if (end.equals("cancelled")) onPredictiveBackCancelled(trial.canvas);
            else {
                long token = onPredictiveBackInvoked(trial.canvas);
                trial.frame(10, true, true, "waits for the change");
                same(half, trial.air(), "waits for the change");
                if (end.equals("closed")) trial.closePicture();
                onPredictiveBackCommitSettled(trial.canvas, token, false);
            }
            same(half, trial.air(), end + " from there");
            draw = trial.frame(60, true, true, end);
            float alpha = pictures(draw, "pb-exit").get(0).alpha;
            if (end.equals("closed")) {
                same(true, alpha > 0 && alpha < 0.125f, "the page fades on from " + alpha);
                trial.flown(1);
            } else {
                same(true, alpha > 0.125f && trial.air().get(0).get(0) < 437.5f, end + ": both return, " + alpha);
            }
            trial.restsWithPicture(!end.equals("closed"), end);
        }
    }

    /** A finger takes the picture over where it flies. */
    private static void takesAFlightOver() {
        var trial = withASharedElement();
        trial.flown(0.5);
        trial.after(60);
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        same(List.of(List.of(250f, 250f, 140f)), trial.air(), "without a jump");
        onPredictiveBackProgressed(trial.canvas, 0.125f, 0, 0);
        var held = trial.air();
        same(true, held.get(0).get(0) > 250, "turns toward the card");
        trial.flown(1);
        same(held, trial.air(), "the picture waits for the finger");
        onPredictiveBackProgressed(trial.canvas, 1, 0, 0);
        trial.after(0);
        same(List.of(List.of(500f, 100f, 80f)), trial.air(), "to the other place");
        onPredictiveBackCancelled(trial.canvas);
        trial.after(100);
        same(true, trial.air().get(0).get(0) < 250, "returns past the interrupted position");
        trial.restsWithPicture(true, "cancelled");
    }

    /** The field moves with its page and neither fades. The picture still moves toward its card. */
    private static void carriesAPictureBesideAField() {
        var trial = withASharedElement();
        trial.flown(1);
        trial.after(400);
        trial.node(32, 3).setKind(KIND_FIELD);
        trial.scene.getNodes().get(3).setChildren(new int[]{30, 31, 32});
        trial.change(new int[0], 2, 3);
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        onPredictiveBackProgressed(trial.canvas, 0.5f, 0, 0);
        var draw = trial.frame(0, true, true, "beside a field");
        same(1f, pictures(draw, "pb-exit").get(0).alpha, "the page stays opaque");
        same(List.of(List.of(437.5f, 137.5f, 95f)), trial.air(), "the picture moves");
        cancelPredictiveBackImmediate(trial.canvas, true);
    }

    /** The change that closes the page also gives the card the picture's name. */
    private static void returnsToANewName() {
        var trial = withASharedElement();
        trial.flown(1);
        trial.after(400);
        returnPicture(trial, List.of(List.of(0f, 400f, 200f)));
        trial = withASharedElement();
        trial.flown(0.5);
        trial.after(60);
        returnPicture(trial, List.of(List.of(250f, 250f, 140f)));
    }

    private static void returnPicture(SlidingPagesTest trial, List<List<Float>> from) {
        trial.name(21, null);
        trial.change(new int[0], 2, 3);
        LayoutNative.part = 0;
        trial.returnsName = true;
        trial.closePicture();
        same(from, trial.air(), "leaves from the displayed box");
        same(1L, copies(trial.after(50), GREEN), "one picture on the way back");
    }

    /** Closing the page leaves a flight in the header alone. */
    private static void leavesAHeaderFlying() {
        var trial = new SlidingPagesTest();
        trial.scene.getShared$main().setView(trial.canvas);
        trial.open();
        trial.after(400);
        trial.node(41, 1).setY(400);
        trial.name(41, "header");
        trial.change(new int[0], 2, 3);
        LayoutNative.part = 0;
        trial.node(42, 1).setY(0);
        trial.name(42, "header");
        trial.change(new int[]{41}, 2, 3);
        trial.scene.getNodes().get(1).setChildren(new int[]{42, 2, 3});
        trial.flown(0.5);
        var midway = trial.air();
        same(1, midway.size(), "header flies");
        trial.close();
        same(midway, trial.air(), "closing the page leaves the header alone");
    }

    /** With no place to go to, the picture moves with its page. */
    private static void staysOnItsPage() {
        var trial = withASharedElement();
        trial.flown(1);
        trial.restsWithPicture(true, "open");
        trial.scene.getNodes().get(21).setY(900);
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        onPredictiveBackProgressed(trial.canvas, 0.5f, 0, 0);
        var draw = trial.after(0);
        same(List.of(true, 1f), List.of(trial.air().isEmpty(), pictures(draw, "pb-exit").get(0).alpha), "a card out of view");
        same(1L, copies(pictures(draw, "pb-exit").get(0).recorded, GREEN), "on its page");
        cancelPredictiveBackImmediate(trial.canvas, true);
    }

    /** An element whose layout transition takes no time stands in its new place, and its page slides as without it. */
    private static void standsWhereItArrives() {
        LayoutNative.part = 0;
        var trial = new SlidingPagesTest();
        trial.scene.getShared$main().setView(trial.canvas);
        trial.picture(2, 500, 100, 80);
        trial.timed(21, 0);
        trial.change(new int[0], 2);
        trial.page(3, YELLOW);
        trial.scene.getNodes().get(30).setY(300);
        trial.picture(3, 0, 400, 200);
        trial.timed(31, 0);
        trial.change(new int[0], 2, 3);
        same(List.of(false, true), List.of(trial.flies(), trial.slides()), "opens");
        trial.frame(60, true, false, "the red page has its own");
        same(List.of(), trial.air(), "above the pages");
        trial.restsWithPicture(true, "open");
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        onPredictiveBackProgressed(trial.canvas, 0.5f, 0, 0);
        var page = pictures(trial.after(0), "pb-exit").get(0);
        same(List.of(1L, 1f), List.of(copies(page.recorded, GREEN), page.alpha), "stays on its page under a finger");
        cancelPredictiveBackImmediate(trial.canvas, true);
        trial.closePicture();
        same(List.of(false, true), List.of(trial.flies(), trial.slides()), "closes");
    }

    /** An element that has the same place on both pages does not keep a page from growing out of its source. */
    private static void growsAroundAnElementInPlace() {
        for (boolean moves : new boolean[]{false, true}) {
            LayoutNative.part = 0;
            var trial = new SlidingPagesTest();
            trial.scene.getShared$main().setView(trial.canvas);
            trial.picture(2, 500, 100, 80);
            trial.change(new int[0], 2);
            trial.page(3, YELLOW);
            trial.picture(3, moves ? 0 : 500, 100, 80);
            trial.source = 20;
            trial.change(new int[0], 2, 3);
            same(List.of(moves, moves, !moves), List.of(trial.flies(), trial.slides(),
                trial.canvas.getPredictiveBack$main().getZooming()), moves ? "slides" : "grows");
        }
    }

    /** A label with a layout transition keeps its size under a finger too. Only its leading edge travels. */
    private static void keepsALabelsSize() {
        for (int rtl : new int[]{0, FLAG_LAYOUT_RTL}) {
            LayoutNative.part = 1;
            var trial = new SlidingPagesTest();
            trial.scene.getShared$main().setView(trial.canvas);
            trial.picture(2, 500, 100, 80);
            trial.change(new int[0], 2);
            trial.openPicture();
            for (int id : new int[]{21, 31}) {
                trial.scene.getNodes().get(id).setKind(KIND_TEXT);
                trial.scene.getNodes().get(id).setFlags(rtl);
                trial.timed(id, 0.3f);
            }
            trial.change(new int[0], 2, 3);
            trial.after(400);
            onPredictiveBackStarted(trial.canvas, 0, 0, false);
            onPredictiveBackProgressed(trial.canvas, 0.5f, 0, 0);
            trial.after(0);
            // Its middle goes from 100 to 540 and is 7/8 of the way.
            same(List.of(List.of(385f, 400f, 200f)), trial.air(), "under the finger");
            LayoutNative.part = 0;
            long token = onPredictiveBackInvoked(trial.canvas);
            trial.closePicture();
            onPredictiveBackCommitSettled(trial.canvas, token, false);
            // The other label takes over with its middle there.
            same(List.of(List.of(445f, 100f, 80f)), trial.air(), "goes on from there");
        }
    }

    /** An element also flies when it changes while the page is on its way. */
    private static void fliesOnTheWay() {
        LayoutNative.part = 0;
        var trial = new SlidingPagesTest();
        trial.scene.getShared$main().setView(trial.canvas);
        trial.page(3, GREEN);
        trial.name(30, "card");
        trial.change(new int[0], 2, 3);
        trial.after(120);
        same(List.of(false, true), List.of(trial.flies(), trial.slides()), "slides");
        trial.card(3, "card");
        trial.change(new int[0], 2, 3);
        same(List.of(true, true), List.of(trial.flies(), trial.slides()), "flies on the way");
    }

    /** Put a view of its own on a page. */
    private void view(int page, int kind) {
        node(page * 10 + 2, page).setKind(kind);
        scene.getNodes().get(page * 10 + 2).setY(200);
        scene.getNodes().get(page * 10 + 2).setHeight(100);
        scene.getNodes().get(page).setChildren(new int[]{page * 10, page * 10 + 2});
    }

    private RenderNode goesOver(int newColor, String why) {
        var draw = after(0);
        var picture = pictures(draw, "page-leaving").get(0);
        same(true, shows(picture.recorded, newColor == RED ? GREEN : RED), why + ": the picture holds the old page");
        same(List.of(1f, 0f), List.of(picture.alpha, picture.x + 0f), why + ": as it was");
        same(List.of(true, 255), List.of(canvasShows(draw, newColor), layer(draw)), why + ": the new page is in place");
        return picture;
    }

    /** What the canvas draws itself, not through a picture. */
    private static boolean canvasShows(Canvas canvas, int color) {
        return canvas.ops.stream().anyMatch(op -> op.color == color)
            || canvas.drawn.keySet().stream().anyMatch(node -> !node.label.equals("page-leaving") && shows(node.recorded, color));
    }

    /** A field or a video cannot fade with the canvas, so a picture of the old page goes over the new page. */
    private static void goesOverAPageWithAView() {
        for (int kind : new int[]{KIND_FIELD, KIND_VIDEO, KIND_NATIVE_VIEW}) for (int page : new int[]{2, 3}) {
            var why = "kind " + kind + " on page " + page;
            var trial = new SlidingPagesTest();
            if (page == 2) trial.view(2, kind);
            trial.page(3, GREEN);
            if (page == 3) trial.view(3, kind);
            trial.change(new int[0], 2, 3);
            var picture = trial.goesOver(GREEN, "opens, " + why);
            var draw = trial.after(60);
            same(true, picture.alpha > 0 && picture.alpha < 0.5f && picture.x < -5, "on its way, " + why);
            // The keyboard or a platform tab bar goes with the old page, and the canvas gets another size.
            trial.canvas.setSizeForTest(400, 756);
            same(1, pictures(trial.after(10), "page-leaving").size(), "a new size, " + why);
            trial.rests(GREEN, "open, " + why);
            trial.change(new int[]{3, 30, 32}, 2);
            picture = trial.goesOver(RED, "closes, " + why);
            draw = trial.after(60);
            same(true, picture.alpha > 0 && picture.alpha < 0.5f && picture.x > 5, "on its way back, " + why);
            trial.rests(RED, "closed, " + why);
        }
    }

    /** A page in place with a field in a scroller. */
    private static SlidingPagesTest scrolledField() {
        var trial = new SlidingPagesTest();
        var root = new FieldScrollLayout(trial.context);
        root.addView(trial.canvas);
        trial.page(3, GREEN);
        trial.node(32, 30).setKind(KIND_FIELD);
        trial.scene.getNodes().get(30).setFlags(FLAG_SCROLLS);
        trial.scene.getNodes().get(30).setChildren(new int[]{32});
        var edit = new ExactFieldHost.ExactEditText(trial.context);
        edit.setPortX(123);
        root.assignPort(edit, 30);
        trial.change(new int[0], 2, 3);
        trial.scene.getEditableIds().add(32);
        trial.after(300);
        same(true, draws(trial.after(0), 123), "the canvas draws the field");
        return trial;
    }

    /** The field stays out of the picture also in a scroller, where the canvas draws it. */
    private static void takesNoPictureOfAField() {
        var trial = scrolledField();
        trial.change(new int[]{3, 30, 32}, 2);
        var picture = trial.goesOver(RED, "closes");
        same(false, draws(picture.recorded, 123), "the picture holds the field");
    }

    /** The canvas itself draws a video that has a mask, but not into a picture. */
    private static void takesNoPictureOfAVideo() {
        var trial = new SlidingPagesTest();
        trial.canvas.setVideoPaint$main(new VideoPaint((node, canvas, w, h) -> Unit.INSTANCE, () -> Unit.INSTANCE, (node, canvas, w, h) -> {
            if (canvas != null) canvas.translate(123, 0);
            return true;
        }, id -> null));
        trial.page(3, GREEN);
        trial.view(3, KIND_VIDEO);
        trial.change(new int[0], 2, 3);
        trial.after(300);
        same(true, draws(trial.after(0), 123), "the canvas draws the video");
        trial.change(new int[]{3, 30, 32}, 2);
        var picture = trial.goesOver(RED, "closes");
        same(false, draws(picture.recorded, 123), "the picture holds the video");
    }

    /** Whether something shows that is this far from the left. */
    private static boolean draws(Canvas canvas, float x) {
        return canvas.ops.stream().anyMatch(op -> op.op.equals("translate") && op.l == x)
            || canvas.drawn.keySet().stream().anyMatch(node -> draws(node.recorded, x));
    }

    /** A video keeps the page from following the finger. It leaves once Back has closed it, and not before. */
    private static void leavesAfterASwipeThatShowedNothing() {
        for (boolean back : new boolean[]{true, false}) {
            var trial = new SlidingPagesTest();
            trial.page(3, GREEN);
            trial.view(3, KIND_VIDEO);
            trial.canvas.setVideoAncestorCheck(id -> id == 3 && trial.scene.getNodes().containsKey(32));
            trial.change(new int[0], 2, 3);
            trial.rests(GREEN, "open");
            onPredictiveBackStarted(trial.canvas, 0, 0, false);
            onPredictiveBackProgressed(trial.canvas, 0.6f, 0, 0);
            trial.rests(GREEN, "under the finger");
            if (!back) {
                onPredictiveBackCancelled(trial.canvas);
                trial.rests(GREEN, "cancelled");
                continue;
            }
            long token = onPredictiveBackInvoked(trial.canvas);
            trial.rests(GREEN, "let go");
            trial.change(new int[]{3, 30, 32}, 2);
            onPredictiveBackCommitSettled(trial.canvas, token, false);
            var picture = trial.goesOver(RED, "closes");
            trial.after(60);
            same(true, picture.alpha > 0 && picture.alpha < 0.5f && picture.x > 5, "on its way after a swipe");
            trial.rests(RED, "closed");
        }
    }

    /** The page goes on from where the finger let it go, without its field. */
    private static void goesOnAfterASwipeWithAField() {
        var trial = scrolledField();
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        onPredictiveBackProgressed(trial.canvas, 0.6f, 0, 0);
        same(true, shows(trial.after(0), GREEN), "under the finger");
        long token = onPredictiveBackInvoked(trial.canvas);
        trial.change(new int[]{3, 30, 32}, 2);
        onPredictiveBackCommitSettled(trial.canvas, token, false);
        var picture = pictures(trial.after(40), "pb-exit");
        same(true, picture.size() == 1 && shows(picture.get(0).recorded, GREEN) && picture.get(0).alpha < 1, "goes on");
        same(false, draws(picture.get(0).recorded, 123), "the picture holds the field");
        trial.rests(RED, "closed");
    }

    private void button(int page) {
        scene.getNodes().get(page * 10).setKind(KIND_PRESSABLE);
        scene.getNodes().get(page * 10).setFlags(FLAG_PRESSABLE);
    }

    private void tap(FieldScrollLayout root, float x, float y) {
        for (int action : new int[]{MotionEvent.ACTION_DOWN, MotionEvent.ACTION_UP}) {
            root.dispatchTouchEvent(MotionEvent.obtain(now, now, action, x, y, 0));
        }
    }

    /** Taps on the old page do nothing until it is gone, neither to it nor to what is in its place. */
    private static void keepsTouchesFromTheOldPage() {
        for (boolean over : new boolean[]{false, true}) for (boolean closing : new boolean[]{false, true}) {
            var why = (closing ? "closes" : "opens") + (over ? " over a page with a view" : "");
            var trial = new SlidingPagesTest(80, 240, 0);
            var root = new FieldScrollLayout(trial.context);
            root.addView(trial.canvas);
            var touched = new int[1];
            var field = new android.view.View(trial.context) {
                @Override public boolean onTouchEvent(MotionEvent event) {
                    touched[0]++;
                    return true;
                }
            };
            trial.page(3, GREEN);
            trial.button(2);
            trial.button(3);
            if (over) trial.view(2, KIND_FIELD);
            if (closing) {
                trial.change(new int[0], 2, 3);
                trial.rests(GREEN, "open");
            }
            trial.tap(root, 100, 50);
            same(List.of(closing ? 30 : 20), trial.pressed, why + " on a tap");
            if (closing) trial.change(new int[]{3, 30}, 2);
            else trial.change(new int[0], 2, 3);
            same(true, trial.slides(), why);
            root.addView(field);
            for (int later : new int[]{0, 60, 40}) {
                trial.after(later);
                trial.tap(root, 100, 50);
            }
            same(List.of(1, 0), List.of(trial.pressed.size(), touched[0]), why + ", and hears no second tap");
            same(true, trial.slides(), why + ", and goes on");
            trial.tap(root, 40, 50);
            same(2, touched[0], why + ", and leaves what is beside the page alone");
            root.removeView(field);
            trial.after(20);
            trial.tap(root, 100, 50);
            same(List.of(closing ? 30 : 20, closing ? 20 : 30), trial.pressed, why + ", and then the new page hears a tap");
        }
    }

    /** The wave of the tap that closes or opens a page goes along with it, and presses nothing again. */
    private static void takesTheRippleAlong() {
        for (boolean over : new boolean[]{false, true}) for (boolean closing : new boolean[]{false, true}) {
            var why = (closing ? "closes" : "opens") + (over ? " over a page with a view" : "");
            var trial = new SlidingPagesTest();
            var root = new FieldScrollLayout(trial.context);
            root.addView(trial.canvas);
            trial.page(3, GREEN);
            trial.button(2);
            trial.button(3);
            if (over) trial.view(2, KIND_FIELD);
            if (closing) {
                trial.change(new int[0], 2, 3);
                trial.rests(GREEN, "open");
            }
            var layer = trial.canvas.getChildAt(0);
            trial.tap(root, 100, 50);
            trial.after(80);
            int whole = wave(layer);
            same(true, whole > 0, "a wave");
            if (closing) trial.change(new int[]{3, 30}, 2);
            else trial.change(new int[0], 2, 3);
            trial.after(0);
            same(List.of(whole, 0f), List.of(wave(layer), layer.getTranslationX() + 0f), why + " with its wave");
            trial.after(50);
            float x = layer.getTranslationX();
            same(true, wave(layer) > 0 && wave(layer) < whole && (closing ? x > 5 : x < -5), why + ", and the wave goes along by " + x);
            trial.after(60);
            same(0, wave(layer), why + ", and the wave is gone with the page");
            same(1, trial.pressed.size(), why + " once");
            trial.after(300);
            trial.tap(root, 100, 50);
            same(true, wave(layer) > 0 && layer.getTranslationX() == 0, "the next wave after it " + why);
        }
        // A wave that ends before its page does asks for no more frames.
        var early = new SlidingPagesTest();
        var parent = new FieldScrollLayout(early.context);
        parent.addView(early.canvas);
        early.page(3, GREEN);
        early.button(2);
        early.tap(parent, 100, 50);
        early.after(320);
        early.change(new int[0], 2, 3);
        early.after(0);
        same(true, early.canvas.getRipple$main().getLeaves(), "a wave that is about to end");
        early.after(60);
        wave(early.canvas.getChildAt(0));
        same(List.of(true, false), List.of(early.slides(), early.canvas.getRipple$main().getLeaves()), "a wave that ended before its page");
        // A change that keeps the page still, or takes its button away, ends the wave.
        var trial = new SlidingPagesTest();
        var root = new FieldScrollLayout(trial.context);
        root.addView(trial.canvas);
        trial.page(3, GREEN);
        trial.button(2);
        trial.tap(root, 100, 50);
        trial.change(true, new int[0], 2, 3);
        trial.after(0);
        same(0, wave(trial.canvas.getChildAt(0)), "a wave on a page that went at once");
    }

    /** The opacity of the wave that a layer draws, or 0. */
    private static int wave(android.view.View layer) {
        var draw = new Canvas();
        layer.draw(draw);
        return draw.ops.stream().filter(op -> op.op.equals("drawCircle")).mapToInt(op -> op.color >>> 24).findFirst().orElse(0);
    }

    /** Someone who explores the screen by touch finds each page where it stays, and Back closes the same page. */
    private static void staysStillForTouchExploration() {
        var trial = new SlidingPagesTest();
        var manager = trial.context.getAccessibilityManagerForTest();
        manager.setEnabledForTest(true);
        manager.setTouchExplorationEnabledForTest(true);
        trial.open();
        trial.rests(GREEN, "opens");
        onPredictiveBackStarted(trial.canvas, 0, 0, false);
        onPredictiveBackProgressed(trial.canvas, 0.6f, 0, 0);
        same(false, trial.canvas.getPredictiveBack$main().isActive(), "follows a finger");
        long token = onPredictiveBackInvoked(trial.canvas);
        same(3L, lastPredictiveBackExpectedVisit(trial.canvas), "the page that Back closes");
        trial.close();
        onPredictiveBackCommitSettled(trial.canvas, token, false);
        same(false, trial.slides(), "slides");
        trial.rests(RED, "closes");
    }

    static void run() {
        goesOverAPageWithAView();
        takesNoPictureOfAField();
        takesNoPictureOfAVideo();
        leavesAfterASwipeThatShowedNothing();
        goesOnAfterASwipeWithAField();
        keepsTouchesFromTheOldPage();
        takesTheRippleAlong();
        staysStillForTouchExploration();
        opens();
        closes();
        playsKeyframes();
        uncoversAField();
        uncoversAViewWhereItIsSeen();
        fadesOverAViewWithoutMoving();
        fadesOnAfterTheSwipe();
        showsAgainAfterTheSwipe();
        turnsRoundOnTheWay();
        waitsForTheChange();
        takesTheFinger();
        goesAtOnce();
        goesAtOnceWhenAsked();
        staysInItsOutlet();
        swipesBesideARail();
        goesOverBesideARail();
        fadesOverTheOutlet();
        goesAtOnceWhenItIsNotInPlace();
        forgetsAPageWhoseChangeFailed();
        drawsOnePageAtATime();
        fadesUnderASharedElement();
        followsTheFinger();
        takesAFlightOver();
        carriesAPictureBesideAField();
        returnsToANewName();
        leavesAHeaderFlying();
        staysOnItsPage();
        fliesOnTheWay();
        standsWhereItArrives();
        growsAroundAnElementInPlace();
        keepsALabelsSize();
        LayoutNative.part = 0;
        SystemClock.setUptimeMillisForTest(1000);
    }
}
