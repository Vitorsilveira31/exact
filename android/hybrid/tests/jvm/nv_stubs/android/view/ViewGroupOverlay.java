package android.view;

import android.graphics.drawable.Drawable;
import java.util.ArrayList;
import java.util.List;

/** What is drawn over the children of a group. */
public class ViewGroupOverlay {
    public final List<Drawable> drawables = new ArrayList<>();
    public void add(Drawable drawable) { drawables.add(drawable); }
    public void remove(Drawable drawable) { drawables.remove(drawable); }
}
