package android.text;

import android.graphics.Paint;
import android.graphics.Typeface;

public class TextPaint extends Paint {
    public int bgColor;
    public int baselineShift;
    public int underlineColor;
    public float underlineThickness;
    public float density = 1;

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

    public float getTextSize() {
        return 0;
    }

    public Typeface getTypeface() {
        return null;
    }

    public String getFontFeatureSettings() {
        return null;
    }

    public void setLetterSpacing(float spacing) {}

    public void setFontFeatureSettings(String settings) {}

    public android.os.LocaleList getTextLocales() {
        return null;
    }

    public void setTextLocales(android.os.LocaleList locales) {}

    public int getFontMetricsInt(FontMetricsInt metrics) {
        throw new UnsupportedOperationException();
    }
}
