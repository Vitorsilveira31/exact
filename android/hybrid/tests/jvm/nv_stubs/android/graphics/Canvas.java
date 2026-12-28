package android.graphics;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** Recording Canvas stub for JVM compositing and layer-order verification. */
public class Canvas {
    public static final class DrawOp {
        public final String op;
        public final float l, t, r, b;
        public final int color;
        public final int alpha;
        public final boolean isClear;
        public final boolean isStroke;
        public float[] radii;
        /** The corners of the path that clips. */
        public List<Float> corners = List.of();

        public DrawOp(String op, float l, float t, float r, float b, int color, int alpha, boolean isClear, boolean isStroke) {
            this.op = op;
            this.l = l;
            this.t = t;
            this.r = r;
            this.b = b;
            this.color = color;
            this.alpha = alpha;
            this.isClear = isClear;
            this.isStroke = isStroke;
        }

        @Override
        public String toString() {
            return op + "(" + l + "," + t + "," + r + "," + b + ",color=0x" +
                Integer.toHexString(color) + ",alpha=" + alpha +
                (isClear ? ",CLEAR" : "") + (isStroke ? ",STROKE" : "") +
                (radii != null ? ",radii=" + Arrays.toString(radii) : "") + ")";
        }
    }

    /** The picture that a software canvas fills, or null for the hardware canvas of a view. */
    private final Bitmap picture;
    private float left, top, clipLeft, clipTop, clipRight, clipBottom;
    private final List<float[]> corners = new ArrayList<>();

    public enum EdgeType { AA }
    public boolean quickReject(float l, float t, float r, float b, EdgeType edge) {
        return left + r <= clipLeft || top + b <= clipTop || left + l >= clipRight || top + t >= clipBottom;
    }

    public Canvas() { this(null); }
    public Canvas(Bitmap bitmap) {
        picture = bitmap;
        if (bitmap != null) {
            clipRight = bitmap.getWidth();
            clipBottom = bitmap.getHeight();
        }
    }

    public boolean isHardwareAccelerated() { return picture == null; }
    public final List<DrawOp> ops = new ArrayList<>();
    private int saveCount = 1;

    private static boolean isClearPaint(Paint p) {
        if (p == null) return false;
        Xfermode x = p.getXfermode();
        return (x instanceof PorterDuffXfermode) && ((PorterDuffXfermode) x).mode == PorterDuff.Mode.CLEAR;
    }

    /** Each node drawn, after how many of the `ops`. */
    public final java.util.LinkedHashMap<RenderNode, Integer> drawn = new java.util.LinkedHashMap<>();
    public void drawRenderNode(RenderNode node) { drawn.put(node, ops.size()); }

    private int saveClip() {
        corners.add(new float[]{left, top, clipLeft, clipTop, clipRight, clipBottom});
        return saveCount++;
    }

    public int save() {
        int id = saveClip();
        ops.add(new DrawOp("save", 0, 0, 0, 0, 0, 255, false, false));
        return id;
    }

    public int saveLayer(float l, float t, float r, float b, Paint paint) {
        int id = saveClip();
        ops.add(new DrawOp("saveLayer", l, t, r, b, 0, paint == null ? 255 : paint.getAlpha(), false, false));
        return id;
    }

    public int saveLayerAlpha(float l, float t, float r, float b, int alpha) {
        int id = saveClip();
        ops.add(new DrawOp("saveLayerAlpha", l, t, r, b, 0, alpha, false, false));
        return id;
    }

    public void restoreToCount(int count) {
        saveCount = Math.max(1, count);
        while (corners.size() >= saveCount) {
            float[] corner = corners.remove(corners.size() - 1);
            left = corner[0];
            top = corner[1];
            clipLeft = corner[2];
            clipTop = corner[3];
            clipRight = corner[4];
            clipBottom = corner[5];
        }
        ops.add(new DrawOp("restore", 0, 0, 0, 0, 0, count, false, false));
    }

    public void restore() { restoreToCount(saveCount - 1); }

    public boolean clipRect(float l, float t, float r, float b) {
        clipLeft = Math.max(clipLeft, left + l);
        clipTop = Math.max(clipTop, top + t);
        clipRight = Math.min(clipRight, left + r);
        clipBottom = Math.min(clipBottom, top + b);
        ops.add(new DrawOp("clipRect", l, t, r, b, 0, 255, false, false));
        return true;
    }

    public boolean clipRect(RectF box) { return clipRect(box.left, box.top, box.right, box.bottom); }

    public boolean clipPath(Path path) {
        RectF rr = path != null ? path.lastRoundRect : null;
        ops.add(new DrawOp("clipPath", rr != null ? rr.left : 0, rr != null ? rr.top : 0,
            rr != null ? rr.right : 0, rr != null ? rr.bottom : 0, 0, 255, false, false));
        if (path != null) ops.get(ops.size() - 1).corners = List.copyOf(path.corners);
        return true;
    }

    public boolean clipOutRect(float l, float t, float r, float b) {
        ops.add(new DrawOp("clipOutRect", l, t, r, b, 0, 255, false, false));
        return true;
    }

    public boolean clipOutPath(Path path) {
        RectF rr = path != null ? path.lastRoundRect : null;
        ops.add(new DrawOp("clipOutPath", rr != null ? rr.left : 0, rr != null ? rr.top : 0,
            rr != null ? rr.right : 0, rr != null ? rr.bottom : 0, 0, 255, false, false));
        if (path != null) ops.get(ops.size() - 1).corners = List.copyOf(path.corners);
        return true;
    }

    public void concat(Matrix m) {
        ops.add(new DrawOp("concat", 0, 0, 0, 0, 0, 255, false, false));
    }

    public void translate(float dx, float dy) {
        left += dx;
        top += dy;
        ops.add(new DrawOp("translate", dx, dy, 0, 0, 0, 255, false, false));
    }

    public void rotate(float degrees) {
        rotate(degrees, 0, 0);
    }

    public void rotate(float degrees, float px, float py) {
        ops.add(new DrawOp("rotate", degrees, px, py, 0, 0, 255, false, false));
    }

    public void scale(float sx, float sy) { scale(sx, sy, 0, 0); }

    public void scale(float sx, float sy, float px, float py) {
        ops.add(new DrawOp("scale", sx, sy, px, py, 0, 255, false, false));
    }

    private void fill(float l, float t, float r, float b, int color) {
        for (int y = Math.max(0, Math.round(t)); y < Math.min(picture.getHeight(), Math.round(b)); y++) {
            for (int x = Math.max(0, Math.round(l)); x < Math.min(picture.getWidth(), Math.round(r)); x++) {
                picture.setPixel(x, y, color);
            }
        }
    }

    public void drawRect(float l, float t, float r, float b, Paint p) {
        if (picture != null) fill(left + l, top + t, left + r, top + b, p.getColor());
        ops.add(new DrawOp("drawRect", l, t, r, b, p != null ? p.getColor() : 0, 255,
            isClearPaint(p), p != null && p.getStyle() == Paint.Style.STROKE));
    }

    public void drawRect(RectF rect, Paint p) {
        drawRect(rect.left, rect.top, rect.right, rect.bottom, p);
    }

    /** `l` and `t` are the first angle and the sweep. */
    public void drawArc(float l, float t, float r, float b, float start, float sweep, boolean centre, Paint p) {
        ops.add(new DrawOp("drawArc", start, sweep, 0, 0, p.getColor(), 255, false, p.getStyle() == Paint.Style.STROKE));
    }

    /** `l` and `t` are the middle, and `r` is the radius. */
    public void drawCircle(float x, float y, float radius, Paint p) {
        ops.add(new DrawOp("drawCircle", x, y, radius, 0, p.getColor(), 255, false, false));
    }

    public void drawGlyphs(int[] ids, int from, float[] places, int at, int count, android.graphics.fonts.Font font, Paint p) {}
    public void drawText(String text, float x, float y, Paint p) {
        ops.add(new DrawOp("drawText", x, y, x, y, p.getColor(), 255, false, false));
    }
    public void drawBitmap(Bitmap bitmap, Rect from, RectF to, Paint p) {
        ops.add(new DrawOp("drawBitmap", to.left, to.top, to.right, to.bottom, 0, 255, false, false));
    }
    public void drawRoundRect(RectF box, float rx, float ry, Paint p) {
        drawRoundRect(box.left, box.top, box.right, box.bottom, rx, ry, p);
    }

    public void drawRoundRect(float l, float t, float r, float b, float rx, float ry, Paint p) {
        ops.add(new DrawOp("drawRoundRect", l, t, r, b, p != null ? p.getColor() : 0, 255,
            isClearPaint(p), p != null && p.getStyle() == Paint.Style.STROKE));
    }

    public void drawPath(Path path, Paint p) {
        RectF rr = path != null ? path.lastRoundRect : null;
        DrawOp op = new DrawOp("drawPath", rr != null ? rr.left : 0, rr != null ? rr.top : 0,
            rr != null ? rr.right : 0, rr != null ? rr.bottom : 0,
            p != null ? p.getColor() : 0, 255,
            isClearPaint(p), p != null && p.getStyle() == Paint.Style.STROKE);
        op.radii = path != null ? path.lastRadii : null;
        ops.add(op);
    }
}
