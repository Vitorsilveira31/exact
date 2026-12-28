package android.graphics;

public class Path {
    public enum Op { DIFFERENCE, INTERSECT }

    public enum Direction {
        CW,
        CCW
    }

    public enum FillType { WINDING, EVEN_ODD }

    private FillType fillType = FillType.WINDING;
    public final java.util.List<Float> points = new java.util.ArrayList<>();
    public float radius;

    public void setFillType(FillType type) { fillType = type; }

    public FillType getFillType() { return fillType; }

    public void moveTo(float x, float y) { points.addAll(java.util.List.of(x, y)); }

    public void lineTo(float x, float y) { points.addAll(java.util.List.of(x, y)); }

    public void cubicTo(float x1, float y1, float x2, float y2, float x3, float y3) {
        points.addAll(java.util.List.of(x1, y1, x2, y2, x3, y3));
    }

    public void close() {}

    public void transform(Matrix matrix, Path to) {
        float[] v = new float[9];
        matrix.getValues(v);
        for (int i = 0; i < points.size(); i += 2) {
            float x = points.get(i), y = points.get(i + 1);
            to.points.addAll(java.util.List.of(v[0] * x + v[1] * y + v[2], v[3] * x + v[4] * y + v[5]));
        }
    }

    public void addCircle(float x, float y, float radius, Direction dir) {
        points.addAll(java.util.List.of(x, y));
        this.radius = radius;
    }

    public void computeBounds(RectF bounds, boolean exact) {
        bounds.set(Float.MAX_VALUE, Float.MAX_VALUE, -Float.MAX_VALUE, -Float.MAX_VALUE);
        for (int i = 0; i < points.size(); i += 2) {
            float x = points.get(i), y = points.get(i + 1);
            bounds.set(Math.min(bounds.left, x), Math.min(bounds.top, y), Math.max(bounds.right, x), Math.max(bounds.bottom, y));
        }
    }

    boolean hasRoundRect = false;
    boolean hasDifference = false;
    float left;
    float top;
    float right;
    float bottom;
    final float[] radii = new float[8];

    public Path() {}

    public void rewind() {
        reset();
    }

    public void reset() {
        hasRoundRect = false;
        hasDifference = false;
    }

    public boolean op(Path path, Op op) {
        if (!hasRoundRect || !path.hasRoundRect) {
            throw new UnsupportedOperationException("Expected two rounded rectangles");
        }
        hasDifference = true;
        return true;
    }

    public void set(Path path) {
        addRoundRect(path.left, path.top, path.right, path.bottom, path.radii, Direction.CW);
        hasDifference = path.hasDifference;
    }

    public void addRect(float left, float top, float right, float bottom, Direction dir) {
        addRoundRect(left, top, right, bottom, 0, 0, dir);
    }

    public void addRoundRect(RectF rect, float[] radii, Direction dir) {
        addRoundRect(rect.left, rect.top, rect.right, rect.bottom, radii, dir);
    }

    public void addRoundRect(float left, float top, float right, float bottom, float[] radii, Direction dir) {
        this.hasRoundRect = true;
        this.left = left;
        this.top = top;
        this.right = right;
        this.bottom = bottom;
        if (radii != null && radii.length >= 8) {
            System.arraycopy(radii, 0, this.radii, 0, 8);
        }
    }

    public void addRoundRect(RectF rect, float rx, float ry, Direction dir) {
        addRoundRect(rect.left, rect.top, rect.right, rect.bottom, rx, ry, dir);
    }

    public void addRoundRect(float left, float top, float right, float bottom, float rx, float ry, Direction dir) {
        this.hasRoundRect = true;
        this.left = left;
        this.top = top;
        this.right = right;
        this.bottom = bottom;
        for (int i = 0; i < 8; i += 2) {
            this.radii[i] = rx;
            this.radii[i + 1] = ry;
        }
    }
}
