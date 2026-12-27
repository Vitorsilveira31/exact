package dev.exact.c23;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.TextView;
import java.util.ArrayList;

// Android breaks and draws the actual serif text. C intersects each
// horizontal line band with the sibling boxes, circles and polygons.
final class TextFlow extends TextView {
    static final class Pan implements View.OnTouchListener {
        private final int node;
        private final float density;
        private final Runnable refresh;
        private float previousX, previousY;

        Pan(int node, float density, Runnable refresh) {
            this.node = node;
            this.density = density;
            this.refresh = refresh;
        }

        @Override public boolean onTouch(View view, MotionEvent e) {
            int action = e.getActionMasked();
            float x = e.getRawX(), y = e.getRawY();
            if (action == MotionEvent.ACTION_DOWN) view.getParent().requestDisallowInterceptTouchEvent(true);
            if (action == MotionEvent.ACTION_MOVE) {
                // The box itself moves after each commit. Screen coordinates
                // keep the delta independent of the new local origin.
                Native.clock();
                if (Native.pointer(node, 32, (x - previousX) / density, (y - previousY) / density) != 0)
                    refresh.run();
            }
            if (action == MotionEvent.ACTION_CANCEL || action == MotionEvent.ACTION_UP)
                view.getParent().requestDisallowInterceptTouchEvent(false);
            previousX = x;
            previousY = y;
            return true;
        }
    }

    static final class Run {
        int start, end;
        float x, y, right;
    }

    final ArrayList<Run> runs = new ArrayList<>();
    private final int node;
    private final Forma forma;
    private final boolean exclusions;
    private final float density;
    private int used;
    private String text = "";
    private float line;

    TextFlow(Context context, int node, Forma forma) {
        this(context, node, forma, true);
    }

    TextFlow(Context context, int node, Forma forma, boolean exclusions) {
        super(context);
        this.exclusions = exclusions;
        this.node = node;
        this.forma = forma;
        density = getResources().getDisplayMetrics().density;
    }

    // Normal paragraphs follow the measured heights of all earlier
    // paragraphs. An absolute column has an explicit offset in the box.
    private float top() {
        ViewGroup parent = (ViewGroup) getParent();
        ViewGroup.MarginLayoutParams lp = (ViewGroup.MarginLayoutParams) getLayoutParams();
        float y = lp.topMargin;
        if (!(parent instanceof FrameLayout)) {
            for (int j = 0; j < parent.getChildCount(); j++) {
                View child = parent.getChildAt(j);
                if (child == this) break;
                if (child.getVisibility() == GONE) continue;
                ViewGroup.MarginLayoutParams prev = (ViewGroup.MarginLayoutParams) child.getLayoutParams();
                y += child.getMeasuredHeight() + prev.topMargin + prev.bottomMargin;
            }
        }
        return y;
    }

    private int take(Paint paint, int start, int stop, float width, boolean unbroken) {
        int n = paint.breakText(text, start, stop, true, width, null);
        int end = start + n;
        if (end >= stop) return stop;
        while (end > start && text.charAt(end) != ' ' && text.charAt(end - 1) != '-') end--;
        // On a narrow fragment the next word may fit after the shape.
        if (end != start || !unbroken) return end;
        return start + Math.max(1, n);
    }

    private void append(int start, int end, float x, float y, float right) {
        if (used == runs.size()) runs.add(new Run());
        Run run = runs.get(used++);
        run.start = start;
        run.end = end;
        run.x = x;
        run.y = y;
        run.right = right;
    }

    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        int width = MeasureSpec.getSize(widthSpec);
        float left = ((ViewGroup.MarginLayoutParams) getLayoutParams()).leftMargin;
        float y = top();
        text = getText().toString();
        Paint paint = getPaint();
        String raw = forma.prop(node, "line-height");
        line = Math.max(1, (raw.endsWith("px") ? density : getTextSize()) * Forma.number(raw));
        int at = 0, lines = 0;
        int fixed = MeasureSpec.getMode(heightSpec) == MeasureSpec.EXACTLY ? MeasureSpec.getSize(heightSpec) : 0;
        used = 0;
        while (width > 0 && at < text.length() && lines < 4096) {
            float dy = lines * line;
            if (fixed > 0 && dy >= fixed) break;
            lines++;
            if (text.charAt(at) == '\n') {
                at++;
                continue;
            }
            int stop = text.indexOf('\n', at);
            if (stop < 0) stop = text.length();
            int n = exclusions
                    ? Native.flowLine(node, left / density, (y + dy) / density, width / density, line / density)
                    : -1;
            for (int j = 0; j < (n < 0 ? 1 : n) && at < stop; j++) {
                float x1 = n < 0 ? 0 : (float) Native.flowLeft(j) * density;
                float x2 = n < 0 ? width : (float) Native.flowRight(j) * density;
                float available = x2 - x1;
                boolean full = available >= width - .01f;
                if (!full && available < 4 * getTextSize()) continue;
                int end = take(paint, at, stop, available, full);
                if (end <= at) continue;
                append(at, end, x1, dy, x2);
                at = end;
                while (at < stop && text.charAt(at) == ' ') at++;
            }
            if (at == stop && at < text.length()) at++;
        }
        if (used < runs.size()) runs.subList(used, runs.size()).clear();
        setMeasuredDimension(width, resolveSize((int) Math.ceil(lines * line), heightSpec));
    }

    @Override protected void onDraw(Canvas canvas) {
        Paint paint = getPaint();
        paint.setColor(getCurrentTextColor());
        float baseline = (line - paint.ascent() - paint.descent()) / 2;
        for (Run run : runs) canvas.drawText(text, run.start, run.end, run.x, run.y + baseline, paint);
    }
}
