package android.view;

/** One corner of a display, in pixels. */
public final class RoundedCorner {
    private final int radius;

    public RoundedCorner(int position, int radius, int centerX, int centerY) { this.radius = radius; }

    public int getRadius() { return radius; }
}
