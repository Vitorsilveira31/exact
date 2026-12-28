package android.graphics;

/** Measures the lines between the points of a path. */
public class PathMeasure {
    private final float length;

    public PathMeasure(Path path, boolean forceClosed) {
        double sum = 0;
        for (int i = 2; i < path.points.size(); i += 2) {
            sum += Math.hypot(path.points.get(i) - path.points.get(i - 2), path.points.get(i + 1) - path.points.get(i - 1));
        }
        length = (float) sum;
    }

    public float getLength() { return length; }

    public boolean nextContour() { return false; }
}
