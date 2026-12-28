package android.graphics;

public class RadialGradient extends Shader {
    private final LinearGradient ramp;
    private final float x;
    private final float y;

    public RadialGradient(float x, float y, float radius, int[] colors, float[] stops, TileMode tile) {
        this.x = x;
        this.y = y;
        ramp = new LinearGradient(0, 0, radius, 0, colors, stops, tile);
    }

    @Override
    int sample(float px, float py) {
        float[] at = {px, py};
        Matrix local = new Matrix();
        Matrix inverse = new Matrix();
        if (getLocalMatrix(local) && local.invert(inverse)) inverse.mapPoints(at);
        return ramp.sample((float) Math.hypot(at[0] - x, at[1] - y), 0);
    }
}
