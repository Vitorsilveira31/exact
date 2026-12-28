package exact.android;

import android.content.Context;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.text.TextPaint;
import android.widget.FrameLayout;
import java.util.Map;
import kotlin.Unit;
import static exact.android.SceneKt.*;

/** `line-height="-exact-gap(4px)"` around stand-in lines. `line_height/LineHeightTest.kt` checks Android's own. */
final class LineRoomTest {
    private static final float GAP = Float.intBitsToFloat(1 << 31 | 4 * 64);

    private static void same(Object expected, Object actual, String label) {
        if (!expected.equals(actual)) throw new AssertionError(label + ": expected <" + expected + ">, got <" + actual + ">");
    }

    /** The height of [text] in a box as wide as one of its words. */
    private static float height(String text, float density, float line, int limit) {
        var out = new float[3];
        new TextMeasurer(density, null, null).measure(text, 16, 400, 0, false, line, 0, false, 50 / density, limit, out);
        return out[1];
    }

    private static void measured() {
        for (float density : new float[]{1, 2, 2.625f}) {
            same(height("aaaa", density, 0, 0), height("aaaa", density, GAP, 0), "one line at " + density);
            same(height("aaaa bbbb cccc", density, 0, 0) + 8, height("aaaa bbbb cccc", density, GAP, 0),
                    "three lines at " + density);
            // Each gap is drawn in whole pixels, and the trimmed box ends at the last baseline.
            same((2 * (20 + (int) (4 * density)) + 16) / density,
                    height("aaaa bbbb cccc", density, GAP, Integer.MIN_VALUE), "trimmed lines at " + density);
        }
    }

    private static void redrawn() throws Exception {
        var measurer = new TextMeasurer(1, null, null);
        var draw = new CanvasPrimitives(1, measurer, new ExactVectorRenderer(new AssetManager()), new ExactThemeState());
        var node = new SceneNode(1);
        node.setText("山");
        draw.drawTextFast(new Canvas(), node, 300, 0, null);
        var layout = node.getCachedLayout();
        same(true, layout != null, "a glyph of another font needs a layout");
        var field = TextMeasurer.class.getDeclaredField("drawPaints");
        field.setAccessible(true);
        var paints = (Map<?, ?>) field.get(measurer);
        paints.clear();
        draw.drawTextFast(new Canvas(), node, 300, 0, null);
        same(true, paints.isEmpty() && node.getCachedLayout() == layout, "a cached layout draws without another paint");
    }

    /** The line limit of a fixed textarea that is [height] tall, in a font of 16 + 4 px with a line gap of 10. */
    private static int limit(float height, float bottom) {
        var context = new Context();
        context.getResources().getDisplayMetrics().density = 1;
        var node = new SceneNode(2);
        node.setKind(KIND_FIELD);
        node.setFlags(FLAG_EDITABLE | FLAG_FIELD_MULTILINE);
        node.setWidth(200);
        node.setHeight(height);
        node.setLineHeight(GAP);
        node.setFieldHints$main(new FieldHints(0, 0, 3, 0, bottom, 0, 0, 0));
        var scene = new SceneState();
        scene.getNodes().put(2, node);
        scene.setRoots(new int[]{2});
        scene.getEditableIds().add(2);
        var root = new FieldScrollLayout(context);
        var host = new ExactFieldHost(context, "test", root, scene, null, () -> true, null,
                (i, r, g, v, s, done) -> {}, (i, r, g, v, s, done) -> {},
                (i, r, g, focus) -> Unit.INSTANCE, () -> false);
        var edit = new GrowingEditText(context);
        edit.paint = new TextPaint(0) {
            @Override public FontMetrics getFontMetrics() {
                var metrics = new FontMetrics();
                metrics.leading = 10;
                return metrics;
            }
            @Override public int getFontMetricsInt(FontMetricsInt out) {
                super.getFontMetricsInt(out);
                if (out != null) out.leading = 10;
                return 30;
            }
        };
        root.addView(edit, new FrameLayout.LayoutParams(0, 0));
        var binding = host.new FieldBinding(2, edit, null);
        binding.setGeneration(node.getGeneration());
        binding.setMultiline(true);
        binding.fieldHints = 0;
        host.bindings.put(2, binding);
        host.sync(false);
        same(3 + 5, edit.getPaddingTop(), "half of the line gap above the first line");
        return edit.getMaxLines();
    }

    private static void fixedField() {
        // Two lines of 20 px have 14 px between them. The 5 px above the first come out of the bottom inset.
        for (int bottom : new int[]{0, 2, 8}) {
            int fits = 3 + 5 + 2 * 20 + 14 + Math.max(bottom - 5, 0);
            same(Integer.MAX_VALUE, limit(fits, bottom), "two lines fit above an inset of " + bottom);
            same(1, limit(fits - 1, bottom), "a pixel too few above an inset of " + bottom);
        }
    }

    public static void main(String[] args) throws Exception {
        measured();
        redrawn();
        fixedField();
    }
}
