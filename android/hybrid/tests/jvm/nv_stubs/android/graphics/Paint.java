package android.graphics;

public class Paint {
    public static final int ANTI_ALIAS_FLAG = 1;

    public enum Cap { ROUND }
    public enum Join { ROUND }
    public void setStrokeCap(Cap cap) {}
    public void setStrokeJoin(Join join) {}
    public Shader setShader(Shader shader) { return null; }

    public enum Style { FILL, STROKE, FILL_AND_STROKE }

    private int color = 0xFF000000;
    private float strokeWidth = 0f;
    private Style style = Style.FILL;
    private Xfermode xfermode = null;

    public static class FontMetrics {
        public float ascent = -16, descent = 4, leading;
    }
    public FontMetrics getFontMetrics() { return new FontMetrics(); }

    public Paint() {}
    public Paint(int flags) {}

    public int getColor() { return color; }
    public void setColor(int c) { color = c; }
    public float getStrokeWidth() { return strokeWidth; }
    public void setStrokeWidth(float w) { strokeWidth = w; }
    public Style getStyle() { return style; }
    public void setStyle(Style s) { style = s; }
    public Xfermode getXfermode() { return xfermode; }
    public Xfermode setXfermode(Xfermode x) {
        xfermode = x;
        return x;
    }
}
