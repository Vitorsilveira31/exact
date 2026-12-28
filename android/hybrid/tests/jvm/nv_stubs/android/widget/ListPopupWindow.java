package android.widget;

import android.content.Context;
import android.util.AttributeSet;
import android.view.View;

/** Its anchor keeps it as a tag. */
public class ListPopupWindow {
    private final Context context;
    private AdapterView.OnItemClickListener listener;
    private PopupWindow.OnDismissListener closed;
    private ListView list;
    public ListAdapter adapter;
    public int width;
    public int scrolledTo = -1;

    public ListPopupWindow(Context context, AttributeSet attributes, int style) { this.context = context; }
    public void setContentWidth(int value) { width = value; }
    public void setAdapter(ListAdapter value) { adapter = value; }
    public void setAnchorView(View anchor) { anchor.setTag(this); }
    public void setModal(boolean value) {}
    public void setOnItemClickListener(AdapterView.OnItemClickListener value) { listener = value; }
    public void setOnDismissListener(PopupWindow.OnDismissListener value) { closed = value; }
    public void show() { list = new ListView(context); }
    public ListView getListView() { return list; }
    public void setSelection(int position) { scrolledTo = position; }
    public void dismiss() {
        if (list == null) return;
        list = null;
        closed.onDismiss();
    }
    /** A list ignores a press on a row that is not enabled. */
    public void press(int position) {
        if (adapter.isEnabled(position)) listener.onItemClick(null, null, position, position);
    }
}
