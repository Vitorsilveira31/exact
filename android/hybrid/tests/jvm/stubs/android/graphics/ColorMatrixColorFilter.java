package android.graphics;

public class ColorMatrixColorFilter extends ColorFilter {
    final float[] matrix;

    public ColorMatrixColorFilter(float[] matrix) {
        this.matrix = matrix;
    }

    /** The opacity that the matrix gives a color. */
    float alpha(int color) {
        float sum = matrix[15] * (color >> 16 & 255) + matrix[16] * (color >> 8 & 255) + matrix[17] * (color & 255)
            + matrix[18] * (color >>> 24) + matrix[19];
        return Math.max(0f, Math.min(255f, sum)) / 255f;
    }
}
