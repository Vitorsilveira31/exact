package android.widget;

import android.content.Context;
import android.view.MotionEvent;

public class EditText extends TextView {
    public EditText(Context context) { super(context); }
    public boolean canScrollVertically(int direction) { return false; }
    private int gravity;
    private float letterSpacing;
    public int getGravity() { return gravity; }
    public void setGravity(int gravity) { this.gravity = gravity; }
    public float getLetterSpacing() { return letterSpacing; }
    public void setLetterSpacing(float spacing) { letterSpacing = spacing; }
    public void setTextSize(int unit, float size) {}
    public void setTypeface(android.graphics.Typeface face) {}
    public void setTextColor(int color) {}
    public void setHintTextColor(int color) {}
    private int[] padding = new int[4];
    public void setPadding(int left, int top, int right, int bottom) { padding = new int[]{left, top, right, bottom}; }
    public android.text.InputFilter[] getFilters() { return new android.text.InputFilter[0]; }
    public int getPaddingLeft() { return padding[0]; }
    public int getPaddingTop() { return padding[1]; }
    public int getPaddingRight() { return padding[2]; }
    public int getPaddingBottom() { return padding[3]; }
    public boolean isLayoutRequested() { return true; }
    private android.os.LocaleList locales = android.os.LocaleList.getDefault();
    public android.os.LocaleList getTextLocales() { return locales; }
    public void setTextLocales(android.os.LocaleList locales) { this.locales = locales; }
    public final void setEditableFactory(android.text.Editable.Factory factory) {}
    public android.text.Editable getText() { return null; }
    @Override public boolean onTouchEvent(MotionEvent event) { return true; }
}
