package android.graphics;

public class DashPathEffect extends PathEffect {
    public final String dashes;

    public DashPathEffect(float[] intervals, float phase) {
        dashes = java.util.Arrays.toString(intervals) + " from " + phase;
    }
}
