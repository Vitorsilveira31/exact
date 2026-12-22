package android.text;

import android.graphics.Paint;
import android.graphics.Typeface;

public class TextPaint extends Paint {
    public TextPaint() {}

    public TextPaint(int flags) {
        super(flags);
    }

    public void setTextSize(float size) {}

    public Typeface setTypeface(Typeface face) {
        return face;
    }

    public float getLetterSpacing() {
        return 0;
    }

    public int getFontMetricsInt(FontMetricsInt metrics) {
        throw new UnsupportedOperationException();
    }
}
