package android.view;

import android.content.Context;
import android.graphics.Canvas;
import android.view.accessibility.AccessibilityEvent;
import java.util.ArrayList;
import java.util.List;

public class ViewGroup extends View implements ViewParent {
    public static final int FOCUS_BEFORE_DESCENDANTS = 131072;
    public static final int FOCUS_AFTER_DESCENDANTS = 262144;
    public static final int FOCUS_BLOCK_DESCENDANTS = 393216;

    public static class LayoutParams {
        public static final int MATCH_PARENT = -1;
        public static final int WRAP_CONTENT = -2;
        public int width;
        public int height;
        public LayoutParams(int w, int h) {
            this.width = w;
            this.height = h;
        }
    }

    public static class MarginLayoutParams extends LayoutParams {
        public int leftMargin;
        public int topMargin;
        public int rightMargin;
        public int bottomMargin;
        public MarginLayoutParams(int w, int h) { super(w, h); }
    }

    private final List<View> children = new ArrayList<>();
    private View firstTouchTarget = null;
    private List<View> hoverTargets = new ArrayList<>();
    private boolean clipChildren = true;
    private boolean clipToPadding = true;
    private int descendantFocusability = FOCUS_BEFORE_DESCENDANTS;

    public ViewGroup(Context context) { super(context); }

    public void setClipChildren(boolean c) { clipChildren = c; }
    public boolean getClipChildren() { return clipChildren; }
    public void setClipToPadding(boolean c) { clipToPadding = c; }
    public int getDescendantFocusability() { return descendantFocusability; }
    public void setDescendantFocusability(int f) { descendantFocusability = f; }

    private final ViewGroupOverlay overlay = new ViewGroupOverlay();
    public ViewGroupOverlay getOverlay() { return overlay; }

    public int getChildCount() { return children.size(); }
    public View getChildAt(int idx) { return (idx >= 0 && idx < children.size()) ? children.get(idx) : null; }
    public int indexOfChild(View child) { return children.indexOf(child); }

    public void addView(View child) { addView(child, children.size(), child.getLayoutParams()); }
    public void addView(View child, int index) { addView(child, index, child.getLayoutParams()); }
    public void addView(View child, LayoutParams lp) { addView(child, children.size(), lp); }
    public void addView(View child, int index, LayoutParams lp) {
        if (child.getParent() != null) throw new IllegalStateException("child already has a parent");
        if (lp != null) child.setLayoutParams(lp);
        children.add(Math.max(0, Math.min(index, children.size())), child);
        child.setParentInternal(this);
    }

    public void removeView(View child) {
        if (children.remove(child)) {
            if (child == firstTouchTarget) cancelTouchTarget(0, 0);
            child.setParentInternal(null);
        }
    }

    protected boolean addViewInLayout(View child, int index, LayoutParams lp, boolean still) {
        addView(child, index < 0 ? children.size() : index, lp);
        return true;
    }
    public void removeViewInLayout(View child) { removeView(child); }

    public void removeAllViews() {
        cancelTouchTarget(0, 0);
        for (View c : new ArrayList<>(children)) {
            c.setParentInternal(null);
        }
        children.clear();
    }

    @Override
    public void draw(Canvas canvas) {
        super.draw(canvas);
        dispatchDraw(canvas);
    }

    public void onDescendantInvalidated(View child, View target) {}
    protected boolean drawChild(Canvas canvas, View child, long drawingTime) { return false; }
    protected void dispatchDraw(Canvas canvas) {
        for (View c : children) {
            if (c.getVisibility() != GONE) c.draw(canvas);
        }
        for (var drawable : overlay.drawables) drawable.draw(canvas);
    }

    private void cancelTouchTarget(long down, long now) {
        View target = firstTouchTarget;
        firstTouchTarget = null;
        if (target == null) return;
        MotionEvent cancel = MotionEvent.obtain(down, now, MotionEvent.ACTION_CANCEL, 0f, 0f, 0);
        try {
            dispatchToChild(target, cancel);
        } finally {
            cancel.recycle();
        }
    }

    private boolean dispatchToChild(View child, MotionEvent event) {
        float x = event.getX();
        float y = event.getY();
        event.offsetLocation(-child.getLeft(), -child.getTop());
        try {
            return child.dispatchTouchEvent(event);
        } finally {
            event.setLocation(x, y);
        }
    }

    @Override
    public boolean dispatchTouchEvent(MotionEvent ev) {
        int action = ev.getActionMasked();
        if (action == MotionEvent.ACTION_DOWN) {
            cancelTouchTarget(ev.getDownTime(), ev.getEventTime());
            for (int i = children.size() - 1; i >= 0; i--) {
                View c = children.get(i);
                if (c.getVisibility() == VISIBLE && dispatchToChild(c, ev)) {
                    firstTouchTarget = c;
                    return true;
                }
            }
            return onTouchEvent(ev);
        }
        View target = firstTouchTarget;
        if (target == null) return onTouchEvent(ev);
        boolean handled = dispatchToChild(target, ev);
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
            firstTouchTarget = null;
        }
        return handled;
    }

    public boolean onInterceptHoverEvent(MotionEvent event) { return false; }

    private boolean hoverChild(View child, MotionEvent event, int action) {
        MotionEvent sent = MotionEvent.obtain(event);
        sent.setAction(action);
        sent.offsetLocation(-child.getLeft(), -child.getTop());
        try {
            return child.dispatchGenericMotionEvent(sent);
        } finally {
            sent.recycle();
        }
    }

    /**
     * As in Android 10 and 16, each child that a hover reaches is a target, also one that leaves the
     * event to others, and a target hears of the exit.
     */
    @Override
    public boolean dispatchHoverEvent(MotionEvent ev) {
        int action = ev.getActionMasked();
        boolean exit = action == MotionEvent.ACTION_HOVER_EXIT;
        boolean intercepted = onInterceptHoverEvent(ev);
        boolean handled = false;
        List<View> old = hoverTargets;
        hoverTargets = new ArrayList<>();
        for (int i = children.size() - 1; i >= 0 && !intercepted && !exit && !handled; i--) {
            View c = children.get(i);
            float x = ev.getX() - c.getLeft();
            float y = ev.getY() - c.getTop();
            if (c.getVisibility() != VISIBLE || x < 0 || y < 0 || x >= c.getWidth() || y >= c.getHeight()) continue;
            boolean entered = !old.remove(c);
            hoverTargets.add(c);
            if (entered) handled = hoverChild(c, ev, MotionEvent.ACTION_HOVER_ENTER);
            if (action == MotionEvent.ACTION_HOVER_MOVE) handled |= hoverChild(c, ev, action);
        }
        for (View c : old) {
            if (action == MotionEvent.ACTION_HOVER_MOVE) hoverChild(c, ev, action);
            boolean left = hoverChild(c, ev, MotionEvent.ACTION_HOVER_EXIT);
            handled |= exit && left;
        }
        return handled;
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent ev) {
        int action = ev.getActionMasked();
        if (action == MotionEvent.ACTION_HOVER_ENTER || action == MotionEvent.ACTION_HOVER_MOVE
                || action == MotionEvent.ACTION_HOVER_EXIT) return super.dispatchGenericMotionEvent(ev);
        for (int i = children.size() - 1; i >= 0; i--) {
            View c = children.get(i);
            if (c.getVisibility() == VISIBLE && c.dispatchGenericMotionEvent(ev)) return true;
        }
        return super.dispatchGenericMotionEvent(ev);
    }

    @Override
    public void addChildrenForAccessibility(ArrayList<View> outChildren) {
        if (getImportantForAccessibility() == IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS) return;
        for (View c : children) {
            if (c.getVisibility() != VISIBLE) continue;
            if (c.getImportantForAccessibility() != IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS) {
                outChildren.add(c);
                c.addChildrenForAccessibility(outChildren);
            }
        }
    }

    public boolean onRequestSendAccessibilityEvent(View child, AccessibilityEvent event) { return true; }
    public boolean requestSendAccessibilityEvent(View child, AccessibilityEvent event) {
        return onRequestSendAccessibilityEvent(child, event);
    }
    public void requestDisallowInterceptTouchEvent(boolean disallowIntercept) {}
    public void notifySubtreeAccessibilityStateChanged(View child, View source, int changeType) {}
}
