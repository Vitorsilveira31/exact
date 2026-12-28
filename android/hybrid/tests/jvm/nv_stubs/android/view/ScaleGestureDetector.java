package android.view;

import android.content.Context;

/** Reports each change of the span, without the slop of a device. */
public class ScaleGestureDetector {
    public interface OnScaleGestureListener {
        boolean onScale(ScaleGestureDetector detector);
        boolean onScaleBegin(ScaleGestureDetector detector);
        void onScaleEnd(ScaleGestureDetector detector);
    }

    public static class SimpleOnScaleGestureListener implements OnScaleGestureListener {
        public boolean onScale(ScaleGestureDetector detector) { return false; }
        public boolean onScaleBegin(ScaleGestureDetector detector) { return true; }
        public void onScaleEnd(ScaleGestureDetector detector) {}
    }

    private final OnScaleGestureListener listener;
    private float span, before, x, y;

    public ScaleGestureDetector(Context context, OnScaleGestureListener listener) { this.listener = listener; }

    public void setQuickScaleEnabled(boolean on) {}
    public boolean isQuickScaleEnabled() { return false; }
    public float getFocusX() { return x; }
    public float getFocusY() { return y; }
    public float getScaleFactor() { return span / before; }

    public boolean onTouchEvent(MotionEvent event) {
        int action = event.getActionMasked();
        if (event.getPointerCount() < 2 || action == MotionEvent.ACTION_POINTER_UP) {
            span = 0;
            return true;
        }
        x = (event.getX(0) + event.getX(1)) / 2;
        y = (event.getY(0) + event.getY(1)) / 2;
        before = span;
        span = (float) Math.hypot(event.getX(0) - event.getX(1), event.getY(0) - event.getY(1));
        if (before == 0) listener.onScaleBegin(this);
        else listener.onScale(this);
        return true;
    }
}
