package android.graphics;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public class Path {
    public enum Direction { CW, CCW }
    public enum Op { DIFFERENCE, INTERSECT, UNION, XOR, REVERSE_DIFFERENCE }

    public enum FillType { WINDING, EVEN_ODD }
    public void setFillType(FillType type) {}

    public RectF lastRoundRect;
    /** The boxes since the last reset, for a region. */
    final List<RectF> rects = new ArrayList<>();
    public float[] lastRadii;
    public int moveCount;
    public int lineCount;
    /** The corners of the lines, one after the other. */
    public final java.util.List<Float> corners = new java.util.ArrayList<>();
    public boolean closed;
    public boolean transformed;
    public boolean opApplied;

    public Path() {}
    public void rewind() { reset(); }
    public void reset() {
        rects.clear();
        lastRoundRect = null;
        lastRadii = null;
        moveCount = 0;
        lineCount = 0;
        corners.clear();
        closed = false;
        transformed = false;
        opApplied = false;
    }
    public void moveTo(float x, float y) { moveCount++; corners.addAll(java.util.List.of(x, y)); }
    public void lineTo(float x, float y) { lineCount++; corners.addAll(java.util.List.of(x, y)); }
    public void close() { closed = true; }
    public void addRect(float left, float top, float right, float bottom, Direction dir) {
        lastRoundRect = new RectF(left, top, right, bottom);
        rects.add(new RectF(lastRoundRect));
        lastRadii = null;
    }
    public void addRect(RectF rect, Direction dir) {
        lastRoundRect = new RectF(rect);
        lastRadii = null;
    }
    public void addRoundRect(RectF rect, float[] radii, Direction dir) {
        lastRoundRect = new RectF(rect);
        lastRadii = radii != null ? Arrays.copyOf(radii, radii.length) : null;
    }
    public void addRoundRect(RectF rect, float rx, float ry, Direction dir) {
        lastRoundRect = new RectF(rect);
    }
    public void addRoundRect(float left, float top, float right, float bottom, float[] radii, Direction dir) {
        lastRoundRect = new RectF(left, top, right, bottom);
        lastRadii = radii != null ? Arrays.copyOf(radii, radii.length) : null;
    }
    public void addRoundRect(float left, float top, float right, float bottom, float rx, float ry, Direction dir) {
        lastRoundRect = new RectF(left, top, right, bottom);
    }
    public void offset(float dx, float dy) {
        var box = lastRoundRect;
        box.set(box.left + dx, box.top + dy, box.right + dx, box.bottom + dy);
        for (var part : rects) part.set(part.left + dx, part.top + dy, part.right + dx, part.bottom + dy);
    }
    public void computeBounds(RectF out, boolean exact) {
        out.set(lastRoundRect);
        for (var box : rects) out.set(Math.min(out.left, box.left), Math.min(out.top, box.top), Math.max(out.right, box.right), Math.max(out.bottom, box.bottom));
    }
    public void transform(Matrix matrix) {
        transformed = true;
        if (lastRoundRect != null && matrix != null) {
            RectF dst = new RectF(lastRoundRect);
            matrix.mapRect(dst);
            lastRoundRect = dst;
        }
    }
    public boolean op(Path path, Op op) {
        opApplied = true;
        if (op == Op.INTERSECT && lastRoundRect != null && path != null && path.lastRoundRect != null) {
            RectF o = path.lastRoundRect;
            lastRoundRect = new RectF(
                Math.max(lastRoundRect.left, o.left),
                Math.max(lastRoundRect.top, o.top),
                Math.min(lastRoundRect.right, o.right),
                Math.min(lastRoundRect.bottom, o.bottom)
            );
        }
        return true;
    }
}
