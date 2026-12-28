package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.graphics.Rect;
import android.widget.FrameLayout;
import exact.android.images.ImageStore;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.ArrayList;
import java.util.List;
import kotlin.Unit;
import static exact.android.SceneKt.*;

/** A video and a web page behind the canvas have the edges of their holes and of the boxes beside them. */
final class MediaEdgesTest {
    private static final int PAGE = 1, LIST = 2, MEDIA = 3, ABOVE = 4, BELOW = 5, LEFT = 6, RIGHT = 7;
    private static final int RED = 0xffff0000;
    private static final float DENSITY = 2.625f;

    private final SceneState scene = new SceneState();
    private final ExactCanvasView canvas;
    private final FrameLayout root;
    private final ExactFrameHost frames;
    private final SceneNode page = node(PAGE, 0, 0, 0, 400, 700, LIST);
    private final SceneNode list = node(LIST, PAGE, 10.3f, 20.7f, 200, 300, MEDIA, ABOVE, BELOW, LEFT, RIGHT);
    private final SceneNode media;
    private int pageWidth;

    private MediaEdgesTest(int kind, float border) {
        var context = new Context();
        context.getResources().getDisplayMetrics().density = DENSITY;
        canvas = new ExactCanvasView(context, scene, new TextMeasurer(DENSITY, null, null), new ImageStore(),
                new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, event, value) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        canvas.setSizeForTest(1050, 1838);
        root = new FrameLayout(context);
        root.addView(canvas);
        frames = new ExactFrameHost(root, scene, canvas, (revision, id, generation, event, value) -> Unit.INSTANCE);
        media = node(MEDIA, LIST, 35.2f, 47.4f, 100.3f, 40.2f);
        media.setKind(kind);
        media.setBorderLeft(border);
        media.setBorderTop(border);
        media.setBorderRight(border);
        media.setBorderBottom(border);
        float right = media.getX() + media.getWidth(), bottom = media.getY() + media.getHeight();
        node(ABOVE, LIST, media.getX(), 27.4f, media.getWidth(), 20).setBgColor(RED);
        node(BELOW, LIST, media.getX(), bottom, media.getWidth(), 20).setBgColor(RED);
        node(LEFT, LIST, 15.2f, media.getY(), 20, media.getHeight()).setBgColor(RED);
        node(RIGHT, LIST, right, media.getY(), 20, media.getHeight()).setBgColor(RED);
        list.setFlags(FLAG_SCROLLS);
        list.setContentHeight(5000);
        list.setContentWidth(5000);
        scene.setRoots(new int[]{PAGE});
        if (kind == KIND_VIDEO) {
            canvas.setVideoAncestorCheck(id -> id == PAGE || id == LIST);
            canvas.setVideoVisibleCheck$main(id -> true);
            canvas.setVideoPaint$main(new VideoPaint((n, c, w, h) -> Unit.INSTANCE, () -> Unit.INSTANCE, null,
                    id -> projected().place(DENSITY)));
        } else {
            var source = "data:text/html,Hello".getBytes();
            var tail = ByteBuffer.allocate(13 + source.length).order(ByteOrder.LITTLE_ENDIAN);
            tail.putInt(0x46575845).putInt(MEDIA).put((byte) 0).putInt(source.length).put(source).flip();
            scene.setVideoTailHook(frames);
            frames.invoke(tail);
        }
    }

    private VideoProjection projected() {
        return ExactVideoHost.Companion.projectVideoGeometry(scene, media, 0, DENSITY, id -> null);
    }

    private SceneNode node(int id, int parent, float x, float y, float w, float h, int... children) {
        var node = new SceneNode(id);
        node.setParentId(parent);
        node.setX(x);
        node.setY(y);
        node.setWidth(w);
        node.setHeight(h);
        node.setChildren(children);
        scene.getNodes().put(id, node);
        return node;
    }

    private static void check(boolean ok, String message) {
        if (!ok) throw new AssertionError(message);
    }

    /** The part of the window that the view shows. */
    private Rect view(String at) {
        int x, y, width, height;
        Rect clip;
        if (media.getKind() == KIND_VIDEO) {
            var place = projected().place(DENSITY);
            x = place.getLeft();
            y = place.getTop();
            width = place.getWidth();
            height = place.getHeight();
            clip = place.getClip();
        } else {
            frames.sync();
            var mount = root.getChildAt(0);
            check(mount.getTranslationX() == Math.round(mount.getTranslationX()), at + ": the page starts between two pixels");
            x = Math.round(mount.getTranslationX());
            y = Math.round(mount.getTranslationY());
            width = mount.getLayoutParams().width;
            height = mount.getLayoutParams().height;
            clip = mount.getClipBounds();
        }
        if (pageWidth == 0) pageWidth = width;
        check(width == pageWidth, at + ": a scroll lays the page out again");
        if (clip == null) return new Rect(x, y, x + width, y + height);
        return new Rect(x + clip.left, y + clip.top, x + clip.right, y + clip.bottom);
    }

    private List<PixelGridTest.Mark> draw() {
        var clear = new ArrayList<PixelGridTest.Mark>();
        var screen = new Canvas();
        canvas.draw(screen);
        screen.ops.replaceAll(o -> o.isClear ? new Canvas.DrawOp("hole", o.l, o.t, o.r, o.b, 0, 0, false, false) : o);
        PixelGridTest.flatten(screen, new PixelGridTest.Place(), clear);
        return clear;
    }

    private void edges(String at) {
        var shown = view(at);
        var marks = draw();
        var hole = marks.stream().filter(m -> m.op().equals("hole")).findFirst().orElseThrow(() -> new AssertionError(at + ": no hole in " + marks));
        var boxes = marks.stream().filter(m -> m.op().equals("drawRect") || m.op().equals("drawRoundRect")).toList();
        int inset = (int) (media.getBorderLeft() * DENSITY);
        if (inset == 0) {
            near(at + ": the left of the hole", shown.left, hole.l());
            near(at + ": the top of the hole", shown.top, hole.t());
            near(at + ": the right of the hole", shown.right, hole.r());
            near(at + ": the bottom of the hole", shown.bottom, hole.b());
        } else {
            // The border hides the edges of the page, and the hole ends with the border.
            float edge = media.getBorderLeft() * DENSITY;
            check(hole.l() < shown.left && shown.left <= hole.l() + edge, at + ": the left border");
            check(hole.r() > shown.right && shown.right >= hole.r() - edge, at + ": the right border");
            check(hole.t() < shown.top && shown.top <= hole.t() + edge, at + ": the top border");
            check(hole.b() > shown.bottom && shown.bottom >= hole.b() - edge, at + ": the bottom border");
        }
        // The solid boxes are the first four after the hole of the media and its border.
        var beside = boxes.subList(boxes.size() - 4, boxes.size());
        near(at + ": the box above", beside.get(0).b(), hole.t());
        near(at + ": the box below", beside.get(1).t(), hole.b());
        near(at + ": the box on the left", beside.get(2).r(), hole.l());
        near(at + ": the box on the right", beside.get(3).l(), hole.r());
    }

    private static void near(String what, float expected, float actual) {
        check(Math.abs(expected - actual) < 0.01f, what + " is at " + actual + ", not " + expected);
    }

    static void run() {
        for (int kind : new int[]{KIND_VIDEO, KIND_FRAME}) for (float border : new float[]{0, 1.3f}) {
            if (kind == KIND_VIDEO && border > 0) continue;
            for (float opacity : new float[]{1, 0.5f}) {
                var test = new MediaEdgesTest(kind, border);
                // A page that fades cuts the hole before its layer.
                test.page.setOpacity(opacity);
                for (int step = 0; step <= 40; step++) {
                    test.list.setScrollX(step * 0.11f);
                    test.list.setScrollY(step * 0.17f);
                    // The boxes also stand at every rest of a pixel.
                    test.list.setX(10.3f + step * 0.03f);
                    test.edges((kind == KIND_VIDEO ? "a video" : "a page") + " with a border of " + border + " at step " + step);
                }
            }
        }
        var cut = new MediaEdgesTest(KIND_FRAME, 0);
        for (int step = 0; step <= 20; step++) {
            cut.list.setHeight(60 + step * 0.13f);
            float edge = Math.round((cut.list.getY() + cut.list.getHeight()) * DENSITY);
            near("the lower edge of a page that its list cuts", edge, cut.view("cut").bottom);
        }
        // The canvas turns the hole around the centre of the layout box, and the page with it.
        var turn = new GestureController.TransformState();
        turn.setRotateDeg(15);
        var turned = VideoGeometryKt.projectMediaGeometry(cut.scene, cut.media, 0, DENSITY, id -> id == MEDIA ? turn : null);
        check(!turned.place(DENSITY).getUpright(), "a turned page keeps the place of the layout");
    }
}
