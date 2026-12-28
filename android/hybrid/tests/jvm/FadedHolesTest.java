package exact.android;

import android.graphics.Canvas;
import android.graphics.RenderNode;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static exact.android.SceneKt.*;

/** The holes that a fading page or overlay leaves for the native views and videos under the canvas. */
final class FadedHolesTest {
    private static final int BLUE = 0xff0000ff;
    private static final int GREEN = 0x00ff00;
    private final CanvasHandoffTest test;
    private final SceneState scene;
    private final SceneNode list;
    private final ExactCanvasView canvas;
    private boolean shadow;

    FadedHolesTest(CanvasHandoffTest test) {
        this.test = test;
        scene = test.scene;
        list = test.list;
        canvas = test.canvas;
    }

    /** The host needs the optional shadows. */
    void fadeShadow() {
        var layer = ByteBuffer.allocate(23).put((byte) 0x80).putFloat(4).putFloat(4).putFloat(0).putFloat(0);
        scene.readShadow$main(scene, list, layer.putInt(0xff000000 | GREEN).rewind());
        shadow = true;
        fadeOverlay(KIND_VIDEO, false);
    }

    void fadeOverlay(int kind, boolean ancestor) {
        var box = scene.getNodes().get(1);
        list.setKind(kind);
        list.setFlags(0);
        list.setBorderLeft(2);
        list.setBorderTop(2);
        list.setBorderRight(2);
        list.setBorderBottom(2);
        list.setBorderColorLeft(BLUE);
        list.setBorderColorTop(BLUE);
        list.setBorderColorRight(BLUE);
        list.setBorderColorBottom(BLUE);
        var fading = ancestor ? box : list;
        var timing = new CanvasTiming(0, 1, 0.2f, 0, 0, 0, 0);
        fading.setMotion$main(new CanvasMotion(0, 0, 0, 0, 0, 1, null, timing, null, 0, 0, 0, null, 0, 1, null));
        scene.getMotionIds$main().add(fading.getId());
        SceneMetadataKt.rebuildGestureAncestors(scene);
        if (kind == KIND_VIDEO) {
            canvas.setVideoAncestorCheck(id -> id == 1);
            canvas.setVideoVisibleCheck$main(id -> ExactVideoHost.Companion.projectVideoGeometry(
                    scene, list, 0, 0, canvas::gestureTransform$main) != null);
            canvas.setVideoPreLayerPunch((c, node, w, h, d, vh, hidden, transform, punch) -> {
                VideoGeometryKt.punchMediaDescendants(c, scene, node, w, h, d, vh, hidden,
                        transform, canvas.getVideoAncestorCheck(), punch, 0);
                return Unit.INSTANCE;
            });
        } else {
            canvas.setNativeViewAncestorCheck$main(id -> id == 1 && fading.getOpacity() > 0);
            canvas.setNativeViewPunchClipOut$main((c, id, d, w, h) ->
                    fading.getOpacity() > 0 ? -1 : ExactCanvasView.PUNCH_SKIP_HIDDEN);
            canvas.setNativeViewPreLayerPunch$main((c, node, w, h, d, vh, hidden, transform, punch) ->
                    punch.invoke(c, list, list.getWidth(), list.getHeight()));
        }
        scene.setGesturesVersion(1);
        canvas.syncGesturesFromScene$main();
        var sample = canvas.gestureTransform$main(fading.getId());
        // Fade out, reverse midway, then fade in from zero with a delay.
        for (float[] frame : new float[][]{{0, 1}, {0, .5f}, {1, .5f}, {0, 0}, {1, 0}, {1, .5f}, {1, 1}}) {
            fading.setOpacity(frame[0]);
            sample.setOpacityOverride(frame[1]);
            var draw = new android.graphics.Canvas();
            canvas.draw(draw);
            boolean open = draw.ops.stream().takeWhile(op -> !op.op.equals("saveLayerAlpha")).anyMatch(op -> op.isClear);
            boolean closed = draw.ops.stream().noneMatch(op -> op.isClear);
            test.expect(frame[0] == 0 ? closed : open,
                    "overlay " + kind + " ancestor=" + ancestor + " target=" + frame[0] + " sample=" + frame[1] + draw.ops);
            if (kind != KIND_VIDEO || ancestor) continue;
            // The canvas opens no layer for the video, so its border fades by itself.
            var border = draw.ops.stream().filter(op -> op.color == BLUE).toList();
            var layers = draw.ops.stream().filter(op -> op.op.equals("saveLayerAlpha")).map(op -> op.alpha).toList();
            test.expect(border.isEmpty() == (frame[1] == 0), "a border at " + frame[1] + ": " + draw.ops);
            test.expect(layers.equals(frame[1] == .5f ? List.of(128) : List.of()), "a border's layer at " + frame[1] + ": " + layers);
            var shadows = draw.ops.stream().filter(op -> (op.color & 0xffffff) == GREEN).map(op -> op.color >>> 24).toList();
            test.expect(shadows.equals(!shadow || frame[1] == 0 ? List.of() : List.of(Math.round(255 * frame[1]))),
                    "a shadow at " + frame[1] + ": " + shadows);
        }
    }

    /** A stacked video lies over its background and under a later box, fades with both, and needs no hole. */
    void stackedVideo() {
        var box = scene.getNodes().get(1);
        box.setOpacity(0.5f);
        box.setChildren(new int[]{3, 4});
        list.setKind(KIND_VIDEO);
        list.setFlags(0);
        list.setOpacity(0.5f);
        list.setBgColor(0xff00ffff);
        addSibling();
        canvas.setVideoAncestorCheck(id -> id == 1);
        canvas.setVideoVisibleCheck$main(id -> true);
        canvas.setVideoPreLayerPunch((c, node, w, h, d, vh, hidden, transform, punch) -> punch.invoke(c, list, 400f, 700f));
        canvas.setVideoPaint$main(new VideoPaint((node, c, w, h) -> Unit.INSTANCE, () -> Unit.INSTANCE, (node, c, w, h) -> {
            var paint = new android.graphics.Paint();
            paint.setColor(0xff123456);
            if (c != null) c.drawRect(0f, 0f, w, h, paint);
            return node == list;
        }, id -> null));
        var seen = shown();
        test.expect(seen.equals(List.of("layer", "layer", "ff00ffff", "ff123456", "ffff0000")), "a stacked video: " + seen);
    }

    private void addSibling() {
        var above = new SceneNode(4);
        above.setParentId(1);
        above.setWidth(20);
        above.setHeight(20);
        above.setBgColor(0xffff0000);
        scene.getNodes().put(4, above);
    }

    /** A poster takes the video's place, over its background and in its fade, until the film shows. */
    void poster(boolean stacked) {
        var box = scene.getNodes().get(1);
        box.setOpacity(0.5f);
        list.setKind(KIND_VIDEO);
        list.setFlags(0);
        list.setOpacity(0.5f);
        list.setBgColor(0xff00ffff);
        list.setImageUrl("assets/cover.png");
        list.setObjectFit(SceneMetadataKt.FIT_CONTAIN);
        canvas.setVideoAncestorCheck(id -> id == 1);
        canvas.setVideoVisibleCheck$main(id -> true);
        canvas.setVideoPreLayerPunch((c, node, w, h, d, vh, hidden, transform, punch) -> punch.invoke(c, list, 400f, 700f));
        var frames = new int[1];
        if (stacked) canvas.setVideoPaint$main(new VideoPaint((node, c, w, h) -> Unit.INSTANCE, () -> Unit.INSTANCE, (node, c, w, h) -> {
            if (c != null) frames[0]++;
            return node == list;
        }, id -> null));
        var context = canvas.getContext();
        var root = new android.widget.FrameLayout(context);
        var controls = new ExactVideoControls(context, root, scene, list.getId(), canvas,
                () -> Unit.INSTANCE, ms -> Unit.INSTANCE, () -> Unit.INSTANCE,
                () -> false, () -> false, () -> false, () -> 0, () -> 1000);
        scene.setVideoControls$main(id -> controls);
        var overlay = (android.view.ViewGroup) root.getChildAt(0);
        // Mark the overlay's draw in the same operation log as the poster.
        var marker = new android.view.View(context) {
            @Override protected void onDraw(Canvas c) {
                if (list.getRadiusTL() > 0) {
                    test.expect(c.ops.get(c.ops.size() - 2).op.equals("clipPath"), "rounded controls");
                }
                var paint = new android.graphics.Paint();
                paint.setColor(BLUE);
                c.drawRect(0, 0, 40, 40, paint);
            }
        };
        overlay.addView(marker);
        var film = new boolean[1];
        canvas.setFilmShows$main(id -> film[0]);
        test.expect(shown().equals(List.of("layer", "layer", "ff00ffff", "picture", "ff0000ff")), "a poster: " + shown());
        controls.tap();
        test.expect(!shown().contains("ff0000ff"), "the hidden bar paints nothing");
        controls.tap();
        int before = canvas.invalidateCount;
        overlay.layout(0, 0, 400, 700);
        test.expect(canvas.invalidateCount > before, "layout redraws the controls over the poster");
        before = canvas.invalidateCount;
        overlay.onDescendantInvalidated(marker, marker);
        test.expect(canvas.invalidateCount > before, "a changed control redraws the poster");
        var behind = new Canvas();
        overlay.draw(behind);
        test.expect(behind.ops.isEmpty(), "the native view does not repeat the bar behind the poster");
        test.expect(!stacked || frames[0] > 0, "a stacked view under a poster is never drawn, so it never gets a frame");
        list.setRadiusTL(16);
        addSibling();
        box.setChildren(new int[]{3, 4});
        var rounded = shown();
        test.expect(rounded.contains("ff0000ff") && rounded.indexOf("ff0000ff") < rounded.indexOf("ffff0000"),
                "controls below the next sibling: " + rounded);
        box.setChildren(new int[]{3});
        list.setRadiusTL(0);
        film[0] = true;
        test.expect(shown().equals(stacked ? List.of("layer", "layer", "ff00ffff") : List.of("hole", "layer", "hole")),
                "a film after its poster: " + shown());
        overlay.draw(behind);
        test.expect(!behind.ops.isEmpty(), "the native view draws the bar over the film");
        film[0] = false;
        list.setImageUrl("");
        test.expect(!shown().contains("picture"), "a video without a poster: " + shown());
    }

    private List<String> shown() {
        var draw = new android.graphics.Canvas();
        canvas.draw(draw);
        var seen = new ArrayList<String>();
        for (var op : draw.ops) {
            if (op.isClear) seen.add("hole");
            else if (op.op.startsWith("saveLayer")) seen.add("layer");
            else if (op.op.equals("drawRect")) seen.add(Integer.toHexString(op.color));
            else if (op.op.equals("drawBitmap")) seen.add("picture");
        }
        return seen;
    }

    /** The holes in the page, then in each recording, for a view in a faded row of a list on a faded page. */
    private List<Long> holesOfFadedPage(int kind, boolean stretched, boolean still) {
        var view = new SceneNode(4);
        view.setKind(kind);
        view.setParentId(5);
        view.setWidth(100);
        view.setHeight(40);
        var row = new SceneNode(5);
        row.setParentId(3);
        row.setWidth(100);
        row.setHeight(40);
        row.setOpacity(0.5f);
        row.setChildren(new int[]{4});
        scene.getNodes().put(4, view);
        scene.getNodes().put(5, row);
        list.setChildren(new int[]{5});
        scene.getNodes().get(1).setOpacity(0.5f);
        canvas.setNativeViewAncestorCheck$main(id -> id == 1 || id == 3 || id == 5);
        canvas.setNativeViewPunchClipOut$main((target, id, density, w, h) -> -1);
        canvas.setNativeViewPreLayerPunch$main((target, node, w, h, density, height, lifted, transform, punch) -> {
            punch.invoke(target, view, 100f, 40f);
            return Unit.INSTANCE;
        });
        if (kind == KIND_VIDEO) {
            canvas.setVideoAncestorCheck(canvas.getNativeViewAncestorCheck$main());
            canvas.setVideoVisibleCheck$main(id -> true);
            canvas.setVideoPreLayerPunch(canvas.getNativeViewPreLayerPunch$main());
            canvas.setNativeViewAncestorCheck$main(id -> false);
        }
        var inRow = new ArrayList<Canvas>();
        int[] frames = {0};
        if (kind == KIND_VIDEO) canvas.setVideoPaint$main(new VideoPaint((node, target, w, h) -> {
            inRow.add(target);
            return Unit.INSTANCE;
        }, () -> {
            frames[0]++;
            return Unit.INSTANCE;
        }, null, id -> null));
        if (still) canvas.getEdges$main().setBehind(List.of(id -> id == 3));
        test.drag();
        test.context.edgeStretched = stretched;
        var frame = new ArrayList<Canvas>();
        frame.add(new Canvas() {
            @Override public boolean isHardwareAccelerated() { return true; }
            @Override public void drawRenderNode(RenderNode node) { frame.add(node.recorded); }
        });
        SdkLevel.at(31, () -> canvas.draw(frame.get(0)));
        test.expect(inRow.equals(kind == KIND_VIDEO && stretched && !still ? List.of(frame.get(1)) : List.of()),
                "the video is drawn in the stretched rows alone");
        if (kind == KIND_VIDEO) test.expect(frames[0] == 1, "finish the video frame even when no row stretches");
        return frame.stream().map(c -> c.ops.stream().filter(op -> op.isClear).count()).toList();
    }

    static void stretchedList() {
        // One hole before the page's layer opens, one before the row's, and one for the view.
        for (int kind : new int[]{KIND_NATIVE_VIEW, KIND_VIDEO}) {
            expectHoles(List.of(3L), holes(kind, false, false), kind + " at rest");
            expectHoles(List.of(0L, kind == KIND_VIDEO ? 0L : 1L), holes(kind, true, false), kind + " stretched");
            expectHoles(List.of(3L), holes(kind, true, true), kind + " in a list that stays still");
        }
    }

    private static List<Long> holes(int kind, boolean stretched, boolean still) {
        return new FadedHolesTest(new CanvasHandoffTest()).holesOfFadedPage(kind, stretched, still);
    }

    private static void expectHoles(List<Long> expected, List<Long> actual, String when) {
        if (!expected.equals(actual)) throw new AssertionError(when + ": holes " + actual + ", expected " + expected);
    }
}
