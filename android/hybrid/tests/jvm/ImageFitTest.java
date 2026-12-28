package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.RectF;
import exact.android.images.ImageStore;
import kotlin.Unit;
import static exact.android.SceneMetadataKt.*;

/** A picture has the same size in layout units on every screen, sharp or blurred. */
public final class ImageFitTest {
    private static final int PIXELS = 120;

    private static void near(float expected, float actual, String label) {
        if (Math.abs(expected - actual) > 0.01f) throw new AssertionError(label + ": expected " + expected + ", got " + actual);
    }

    /** The left and right edge, in layout units, of the picture in a square box. */
    private static float[] shown(float density, int fit, float side, float radius) {
        var context = new Context();
        context.getResources().getDisplayMetrics().density = density;
        var scene = new SceneState();
        var images = new ImageStore();
        images.side = PIXELS;
        var canvas = new ExactCanvasView(context, scene, new TextMeasurer(density, null, null), images,
                new ExactVectorRenderer(new AssetManager()), new ExactThemeState(),
                (revision, id, generation) -> Unit.INSTANCE, (id, y) -> Unit.INSTANCE,
                (revision, id, generation, kind, value) -> Unit.INSTANCE, () -> Unit.INSTANCE);
        canvas.setSizeForTest(2000, 2000);
        var image = new SceneNode(1);
        image.setKind(SceneKt.KIND_IMAGE);
        image.setImageUrl("https://example.com/logo.png");
        image.setObjectFit(fit);
        image.setWidth(side);
        image.setHeight(side);
        image.setRadiusTL(radius);
        image.setRadiusTR(radius);
        image.setRadiusBR(radius);
        image.setRadiusBL(radius);
        scene.getNodes().put(1, image);
        scene.setRoots(new int[]{1});
        var screen = new Canvas();
        canvas.draw(screen);
        var op = screen.ops.stream().filter(o -> o.op.equals(radius > 0 ? "drawRoundRect" : "drawBitmap")).findFirst().orElseThrow();
        near(op.l, op.t, "a square picture");
        near(op.r, op.b, "a square picture");
        if (radius > 0) {
            // The shader places the picture itself, which the rounded rectangle only shows a part of.
            var place = new Matrix();
            image.getCachedShader().getLocalMatrix(place);
            var at = new RectF(0, 0, PIXELS, PIXELS);
            place.mapRect(at);
            return new float[]{op.l / density, op.r / density, at.left / density, at.right / density};
        }
        return new float[]{op.l / density, op.r / density, op.l / density, op.r / density};
    }

    /** The red of the row across an edge that the blur of 4 layout units has made soft. */
    private static int[] blurred(float density, int fit, float side) {
        var picture = Bitmap.createBitmap(PIXELS, PIXELS, Bitmap.Config.ARGB_8888);
        for (int y = 0; y < PIXELS; y++) {
            for (int x = 0; x < PIXELS; x++) picture.setPixel(x, y, x < PIXELS / 2 ? 0xff000000 : 0xffff0000);
        }
        // The store asks for no size where the picture keeps its own.
        int box = fit == FIT_NONE ? 0 : Math.round(side * density);
        var soft = ImageBlurKt.blurred(picture, box, box, ImageBlurKt.blurredFit(fit, 4 * density, density));
        near(PIXELS, soft.getWidth(), "the size of a blurred picture");
        var row = new int[PIXELS];
        for (int x = 0; x < PIXELS; x++) row[x] = soft.getPixel(x, PIXELS / 2) >>> 16 & 255;
        return row;
    }

    /** The middle of the box lies between two pixels, and the edges of the picture must not. */
    private static void keepsEdgesSharp() {
        for (int fit : new int[]{FIT_CONTAIN, FIT_SCALE_DOWN, FIT_NONE}) {
            var at = new RectF();
            CanvasPrimitivesKt.fitImage(at, fit, 25, 25, 48, 25, 1);
            near(12, at.left, "the left edge of a sharp picture");
            near(37, at.right, "the right edge of a sharp picture");
        }
        var cover = new RectF();
        CanvasPrimitivesKt.fitImage(cover, FIT_COVER, 30, 25, 25, 25, 1);
        near(-2.5f, cover.left, "a picture that covers its box");
    }

    public static void main(String[] args) {
        keepsEdgesSharp();
        for (float density : new float[]{1, 2.625f}) {
            for (float radius : new float[]{0, 8}) {
                String at = " at " + density + " with corners of " + radius;
                for (int fit : new int[]{FIT_NONE, FIT_SCALE_DOWN}) {
                    var large = shown(density, fit, 200, radius);
                    near(40, large[0], "the left edge in a large box" + at);
                    near(160, large[1], "the right edge in a large box" + at);
                }
                var small = shown(density, FIT_SCALE_DOWN, 72, radius);
                near(0, small[0], "a picture that shrinks" + at);
                near(72, small[1], "a picture that shrinks" + at);
                // The corners belong to the visible part of the picture, which the box cuts.
                var cut = shown(density, FIT_NONE, 72, radius);
                near(radius > 0 ? 0 : -24, cut[0], "a picture that is cut" + at);
                near(radius > 0 ? 72 : 96, cut[1], "a picture that is cut" + at);
                near(-24, cut[2], "the whole of a picture that is cut" + at);
                near(96, cut[3], "the whole of a picture that is cut" + at);
            }
        }
        for (float[] box : new float[][]{{FIT_NONE, 200}, {FIT_NONE, 72}, {FIT_SCALE_DOWN, 200}, {FIT_SCALE_DOWN, 72}}) {
            var low = blurred(1, (int) box[0], box[1]);
            var high = blurred(2.625f, (int) box[0], box[1]);
            // The blur is kept in sixteenths of a device pixel, and a wide one is drawn from fewer pixels.
            for (int x = 0; x < PIXELS; x++) {
                if (Math.abs(low[x] - high[x]) > 6) {
                    throw new AssertionError("fit " + box[0] + " in " + box[1] + " blurs pixel " + x + " to " + low[x] + " and " + high[x]);
                }
            }
        }
        System.out.println("ImageFitTest passed");
    }
}
