package android.widget;

import android.content.Context;
import android.graphics.drawable.Drawable;
import android.text.TextPaint;
import android.util.AttributeSet;
import android.view.View;

public class TextView extends View {
    public void setTextColor(int color) {}
    public void setTextSize(int unit, float size) {}
    public void setFontFeatureSettings(String features) {}
    public void setSingleLine(boolean value) {}
    public TextPaint paint = new TextPaint(0);
    public TextPaint getPaint() { return paint; }
    private float spacing;
    public float getLineSpacingExtra() { return spacing; }
    public void setLineSpacing(float add, float multiplier) { spacing = add; }
    /** The spacing counts for every line, also the last. */
    public int getLineHeight() { return paint.getFontMetricsInt(null) + Math.round(spacing); }
    public boolean isFallbackLineSpacing() { return true; }
    public void setFallbackLineSpacing(boolean value) {}
    private int maxLines = Integer.MAX_VALUE;
    public int getMaxLines() { return maxLines; }
    public void setMaxLines(int lines) { maxLines = lines; }
    private CharSequence text = "";
    private boolean scrollsHorizontally;
    public boolean isHorizontallyScrollable() { return scrollsHorizontally; }
    public void setHorizontallyScrolling(boolean value) { scrollsHorizontally = value; }
    public TextView(Context context) { super(context); }
    public TextView(Context context, AttributeSet attributes, int style) { super(context); }
    public CharSequence getText() { return text; }
    public final void setText(CharSequence value) { text = value; }
    public int getHighlightColor() { return 0x6633b5e5; }
    public Drawable getTextSelectHandleLeft() { return new Drawable(); }
    public Drawable getTextSelectHandleRight() { return new Drawable(); }
    public android.content.res.ColorStateList getTextColors() { return new android.content.res.ColorStateList(); }
}
