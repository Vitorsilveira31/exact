package android.graphics;

public final class Rect {
    public int left;
    public int top;
    public int right;
    public int bottom;

    public Rect() {}
    public Rect(int l, int t, int r, int b) {
        left = l;
        top = t;
        right = r;
        bottom = b;
    }

    public Rect(Rect r) {
        if (r != null) {
            left = r.left;
            top = r.top;
            right = r.right;
            bottom = r.bottom;
        }
    }

    public void set(int l, int t, int r, int b) {
        left = l;
        top = t;
        right = r;
        bottom = b;
    }
    public void set(Rect r) { set(r.left, r.top, r.right, r.bottom); }
    public boolean intersect(int l, int t, int r, int b) {
        if (left >= r || right <= l || top >= b || bottom <= t) return false;
        set(Math.max(left, l), Math.max(top, t), Math.min(right, r), Math.min(bottom, b));
        return true;
    }
    public void sort() {
        set(Math.min(left, right), Math.min(top, bottom), Math.max(left, right), Math.max(top, bottom));
    }
    public int width() { return right - left; }
    public int height() { return bottom - top; }
    public float exactCenterX() { return (left + right) * 0.5f; }
    public float exactCenterY() { return (top + bottom) * 0.5f; }
    public boolean isEmpty() { return left >= right || top >= bottom; }

    @Override
    public boolean equals(Object o) {
        if (this == o) return true;
        if (!(o instanceof Rect)) return false;
        Rect r = (Rect) o;
        return left == r.left && top == r.top && right == r.right && bottom == r.bottom;
    }

    @Override
    public int hashCode() {
        int res = left;
        res = 31 * res + top;
        res = 31 * res + right;
        res = 31 * res + bottom;
        return res;
    }
    public boolean contains(int x, int y) { return x >= left && x < right && y >= top && y < bottom; }
    public boolean intersect(Rect r) { return intersect(r.left, r.top, r.right, r.bottom); }
    public void offset(int dx, int dy) { set(left + dx, top + dy, right + dx, bottom + dy); }
    public void union(Rect r) {
        if (isEmpty()) set(r);
        else set(Math.min(left, r.left), Math.min(top, r.top), Math.max(right, r.right), Math.max(bottom, r.bottom));
    }
}
