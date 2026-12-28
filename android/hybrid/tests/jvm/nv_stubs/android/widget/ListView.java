package android.widget;

import android.content.Context;
import android.view.ViewGroup;

public class ListView extends ViewGroup {
    private int choiceMode;
    private int checked = -1;
    public ListView(Context context) { super(context); }
    public void setChoiceMode(int mode) { choiceMode = mode; }
    /** A list without a choice mode checks nothing. */
    public void setItemChecked(int position, boolean value) { if (choiceMode != 0) checked = value ? position : -1; }
    public int getCheckedItemPosition() { return checked; }
}
