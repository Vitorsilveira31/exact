package android.util;

/** Text of the default size. */
public class TypedValue {
    public static final int COMPLEX_UNIT_SP = 2;

    public static float applyDimension(int unit, float value, DisplayMetrics metrics) { return value * metrics.density; }
}
