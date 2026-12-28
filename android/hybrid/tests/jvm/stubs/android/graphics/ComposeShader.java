package android.graphics;

/** Draws the second shader over the first. */
public class ComposeShader extends Shader {
    private final Shader below;
    private final Shader above;

    public ComposeShader(Shader below, Shader above, PorterDuff.Mode mode) {
        if (mode != PorterDuff.Mode.SRC_OVER) throw new IllegalArgumentException("mode " + mode);
        this.below = below;
        this.above = above;
    }

    @Override
    int sample(float x, float y) {
        int top = above.sample(x, y);
        int bottom = below.sample(x, y);
        float over = (top >>> 24) / 255f;
        float under = (bottom >>> 24) / 255f * (1 - over);
        float alpha = over + under;
        if (alpha == 0) return 0;
        int out = Math.round(alpha * 255) << 24;
        for (int shift = 0; shift < 24; shift += 8) {
            float mixed = (top >>> shift & 0xFF) * over + (bottom >>> shift & 0xFF) * under;
            out |= Math.round(mixed / alpha) << shift;
        }
        return out;
    }
}
