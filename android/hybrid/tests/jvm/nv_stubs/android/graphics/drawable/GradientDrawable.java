package android.graphics.drawable;

public class GradientDrawable extends Drawable {
    public enum Orientation { BOTTOM_TOP }
    public GradientDrawable() {}
    public GradientDrawable(Orientation orientation, int[] colors) {}
    public int color;
    public void setColor(int color) { this.color = color; }
    public void setCornerRadius(float radius) {}
    public void setStroke(int width, int color) {}
}
