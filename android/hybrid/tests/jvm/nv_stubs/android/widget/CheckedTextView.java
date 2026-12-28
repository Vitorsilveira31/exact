package android.widget;

import android.content.Context;

public class CheckedTextView extends TextView implements Checkable {
    private boolean checked;
    public CheckedTextView(Context context) { super(context); }
    public boolean isChecked() { return checked; }
    public void setChecked(boolean value) { checked = value; }
    public void toggle() { checked = !checked; }
}
