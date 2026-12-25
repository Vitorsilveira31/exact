package android.view;

import android.graphics.Rect;

public class ActionMode {
    public interface Callback {
        boolean onCreateActionMode(ActionMode mode, Menu menu);
        boolean onPrepareActionMode(ActionMode mode, Menu menu);
        boolean onActionItemClicked(ActionMode mode, MenuItem item);
        void onDestroyActionMode(ActionMode mode);
    }
    public abstract static class Callback2 implements Callback {
        public void onGetContentRect(ActionMode mode, View view, Rect out) {}
    }

    private Callback2 callback;
    ActionMode(Callback2 callback) { this.callback = callback; }
    public void hide(long duration) {}
    public void invalidate() {}
    public void invalidateContentRect() {}
    public void finish() {
        var ending = callback;
        callback = null;
        if (ending != null) ending.onDestroyActionMode(this);
    }
    public boolean isShown() { return callback != null; }
}
