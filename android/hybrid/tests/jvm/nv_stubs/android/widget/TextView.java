package android.widget;

import android.content.Context;
import android.graphics.drawable.Drawable;
import android.view.View;

public class TextView extends View {
    public TextView(Context context) { super(context); }
    public int getHighlightColor() { return 0x6633b5e5; }
    public Drawable getTextSelectHandleLeft() { return new Drawable(); }
    public Drawable getTextSelectHandleRight() { return new Drawable(); }
}
