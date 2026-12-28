package android.widget;

import android.content.Context;
import android.graphics.drawable.Drawable;
import android.view.View;

public class ImageView extends View {
    public enum ScaleType { FIT_CENTER }
    public ImageView(Context context) { super(context); }
    public void setScaleType(ScaleType type) {}
    public void setImageDrawable(Drawable image) {}
}
