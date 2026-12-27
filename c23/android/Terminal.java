package dev.exact.c23;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.RectF;
import android.graphics.Typeface;
import android.os.SystemClock;
import android.view.MotionEvent;
import android.view.View;
import android.widget.LinearLayout;
import java.util.ArrayList;
import static dev.exact.c23.Native.decode;

/** The surface sample displays synthetic request lines supplied by C.
 * It never starts a command interpreter or connects to a terminal device. */
final class Terminal {
    private final Context context;
    private final View page;
    private final Forma style;
    private final Runnable refresh;
    private final Runnable draw = this::sync;
    private final ArrayList<Screen> screens = new ArrayList<>();
    private boolean running, updating;

    Terminal(Context context, View page, Forma style, Runnable refresh) {
        this.context = context;
        this.page = page;
        this.style = style;
        this.refresh = refresh;
    }

    View create(int node) {
        if ("terminal".equals(style.prop(node, "surface"))) {
            Screen screen = new Screen(context, node);
            screens.add(screen);
            return screen;
        }
        if ("wrap".equals(style.prop(node, "flex-wrap")) && style.has(node, "flex-grow"))
            return new Board(context, Native.gap(node));
        return null;
    }

    void active(boolean active) {
        running = active;
        sync();
    }

    void sync() {
        if (updating) return;
        page.removeCallbacks(draw);
        if (!running) return;
        double now = SystemClock.uptimeMillis();
        boolean changed = false, measuring = false, lines = false;
        for (Screen screen : screens) {
            int i = screen.node;
            if (Native.visible(i) == 0) continue;
            changed |= Native.terminalTick(i, now) != 0;
            int frame = Native.terminalFrame(i);
            measuring |= frame > 0;
            lines |= frame == 0 && "lines".equals(style.prop(i, "work"));
            screen.invalidate();
        }
        if (changed) {
            updating = true;
            try { refresh.run(); } finally { updating = false; }
        }
        if (measuring) page.postOnAnimation(draw);
        else if (lines) page.postDelayed(draw, 100);
    }

    // A 45% flex basis places two panes per line. The final pane can
    // take the full width of a spare line, just like the single-pane case.
    static final class Board extends LinearLayout {
        private final int gap;
        Board(Context context, int gap) {
            super(context);
            setOrientation(HORIZONTAL);
            this.gap = Math.round(gap * getResources().getDisplayMetrics().density);
        }

        private void layoutChildren(int w, int h, boolean layout) {
            int count = 0;
            for (int i = 0; i < getChildCount(); i++) if (getChildAt(i).getVisibility() != GONE) count++;
            int columns = w * .1f >= gap ? 2 : 1;
            int rows = (count + columns - 1) / columns;
            if (rows == 0) return;
            int height = Math.max(0, (h - gap * (rows-1)) / rows), index = 0;
            for (int i = 0; i < getChildCount(); i++) {
                View child = getChildAt(i);
                if (child.getVisibility() == GONE) continue;
                int row = index / columns, col = index % columns;
                int n = Math.min(columns, count - row * columns);
                int width = (w - gap * (n-1)) / n;
                int x = col * (width + gap), y = row * (height + gap);
                if (layout) child.layout(x, y, x+width, y+height);
                else child.measure(MeasureSpec.makeMeasureSpec(width, MeasureSpec.EXACTLY),
                        MeasureSpec.makeMeasureSpec(height, MeasureSpec.EXACTLY));
                index++;
            }
        }

        @Override protected void onMeasure(int width, int height) {
            int w = MeasureSpec.getSize(width), h = MeasureSpec.getSize(height);
            layoutChildren(w, h, false);
            setMeasuredDimension(w, h);
        }

        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            layoutChildren(r-l, b-t, true);
        }
    }

    static final class Screen extends View {
        final int node;
        private final Paint ink = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Paint nearest = new Paint();
        private final RectF area = new RectF();
        private final float density;
        private float previousY, span, lineHeight;
        private Bitmap grid;
        private int[] cells;
        private static final int COLS = 200, ROWS = 60;

        Screen(Context context, int node) {
            super(context);
            this.node = node;
            density = getResources().getDisplayMetrics().density;
            ink.setTypeface(Typeface.MONOSPACE);
            setBackgroundColor(0xff0d0d12);
            setFocusable(true);
            setOnGenericMotionListener((v, e) -> {
                if (e.getActionMasked() != MotionEvent.ACTION_SCROLL) return false;
                Native.terminalScroll(node, -3 * e.getAxisValue(MotionEvent.AXIS_VSCROLL));
                invalidate();
                return true;
            });
        }

        private float line() {
            ink.setTextSize((float)Native.terminalSize(node) * density);
            return Math.max(1, (float)Math.ceil(ink.getFontSpacing()));
        }

        @Override protected void onDraw(Canvas c) {
            int frame = Native.terminalFrame(node);
            if (frame < 0) return;
            lineHeight = line();
            float width = ink.measureText("M");
            int rows = frame > 0 ? ROWS : Math.max(1, (int)Math.ceil(getHeight()/lineHeight));
            if (frame > 0) {
                if (grid == null) {
                    grid = Bitmap.createBitmap(COLS, ROWS, Bitmap.Config.ARGB_8888);
                    cells = new int[COLS*ROWS];
                }
                for (int row = 0; row < ROWS; row++) {
                    int color = 0xff000000 | ((row*4)<<16) | ((frame%128)<<8);
                    for (int x = 0; x < COLS; x++) cells[row*COLS+x] = color | (x/2);
                }
                grid.setPixels(cells, 0, COLS, 0, 0, COLS, ROWS);
                area.set(0, 0, COLS*width, ROWS*lineHeight);
                c.drawBitmap(grid, null, area, nearest);
            }
            float y = -ink.ascent();
            for (int row = 0; row < rows; row++) {
                String text = decode(Native.terminalRow(node, row, rows));
                ink.setColor(frame == 0 && text.contains(" 500 ") ? 0xffff786e : 0xffdedede);
                c.drawText(text, 0, y, ink);
                y += lineHeight;
            }
        }

        @Override public boolean onTouchEvent(MotionEvent e) {
            if (Native.terminalFrame(node) < 0) return false;
            int action = e.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                getParent().requestDisallowInterceptTouchEvent(true);
                previousY = e.getY();
                span = 0;
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                getParent().requestDisallowInterceptTouchEvent(false);
                span = 0;
            } else if (action == MotionEvent.ACTION_POINTER_UP) {
                span = 0;
                previousY = e.getY(e.getActionIndex() == 0 ? 1 : 0);
            } else if (e.getPointerCount() >= 2) {
                float next = (float)Math.hypot(e.getX(1)-e.getX(), e.getY(1)-e.getY());
                if (span > 0 && next > 0) Native.terminalZoom(node, next/span);
                span = next;
                invalidate();
            } else if (action == MotionEvent.ACTION_MOVE) {
                Native.terminalScroll(node, (previousY-e.getY()) / (lineHeight > 0 ? lineHeight : line()));
                previousY = e.getY();
                invalidate();
            }
            return true;
        }
    }
}
