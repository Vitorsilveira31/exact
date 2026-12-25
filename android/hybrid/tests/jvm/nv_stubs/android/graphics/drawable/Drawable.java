package android.graphics.drawable;

import android.graphics.Canvas;
import android.graphics.Rect;

public class Drawable {
    private final Rect bounds = new Rect();
    public int getIntrinsicWidth() { return 40; }
    public int getIntrinsicHeight() { return 40; }
    public void setBounds(int l, int t, int r, int b) { bounds.set(l, t, r, b); }
    public final Rect getBounds() { return bounds; }
    public void draw(Canvas canvas) { canvas.drawRect(bounds.left, bounds.top, bounds.right, bounds.bottom, null); }
}
