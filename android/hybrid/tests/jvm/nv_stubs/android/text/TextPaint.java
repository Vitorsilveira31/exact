package android.text;

import android.graphics.Paint;

public class TextPaint extends Paint {
    public float density = 1;
    public int bgColor;
    public int baselineShift;
    public int underlineColor;
    public float underlineThickness;

    public TextPaint(int flags) { super(flags); }
    public TextPaint(Paint paint) { super(paint); }
    public void set(TextPaint paint) { super.set(paint); }
}
