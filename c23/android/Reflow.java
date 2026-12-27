package dev.exact.c23;

import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.Path;
import android.text.TextUtils;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.ArrayList;
import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

// Reflow's C providers return a new window on scroll, all 36 cards on
// shuffle and just the ball positions or glyph rows on a clock step.
final class Reflow {
    private final Main main;
    private final Forma forma;
    private final Tour fonts;
    private final VariableType layout;
    private final View[] views;
    private final float density;
    private final ArrayList<Integer> rows = new ArrayList<>(), balls = new ArrayList<>();
    private TextFlow prose;

    Reflow(Main main, Forma forma, Tour fonts, VariableType layout, View[] views) {
        this.main = main;
        this.forma = forma;
        this.fonts = fonts;
        this.layout = layout;
        this.views = views;
        density = main.getResources().getDisplayMetrics().density;
    }

    private int dp(float length) { return Math.round(length * density); }
    private int px(int node, String key) { return dp(Forma.number(forma.prop(node, key))); }
    private static float fraction(String value) {
        return value.endsWith("%") ? Forma.number(value.substring(0, value.length() - 1)) / 100 : 0;
    }

    View create(int node) {
        int parent = Native.parent(node);
        if (parent < 0) return null;
        String id = decode(Native.id(node)), group = decode(Native.id(parent));
        if (id.equals("wall") || group.equals("masonry")) return new Deck(node, id.equals("wall"));
        if (id.equals("wall-scroll")) return new Window(node);
        if (forma.has(node, "clip-path")) return new Cutout();
        if (group.equals("ascii-art")) return new Typeset(node);
        if (id.startsWith("mag-") || id.equals("spread-quote-text")
                || Native.kind(node) == Native.TEXT && "pre-wrap".equals(forma.prop(node, "white-space")))
            return new TextFlow(main, node, forma, false);
        return null;
    }

    void attach(int node, View view) {
        if (node == 0) return;
        String parent = decode(Native.id(Native.parent(node)));
        if (parent.equals("ascii-art")) rows.add(node);
        if (parent.equals("balls-page")) {
            if (view instanceof TextFlow) prose = (TextFlow)view;
            else balls.add(node);
        }
        if (view instanceof TextView) ((TextView)view).getPaint().setSubpixelText(true);
    }

    void hide(View view) {
        if (view instanceof Deck && ((Deck)view).cards.getChildCount() > 0) ((Deck)view).cards.removeAllViews();
        if (view instanceof Window && view.getScrollY() != 0) view.scrollTo(0, 0);
    }

    void update(int node, View view) {
        if (view instanceof Deck) ((Deck)view).bind();
        if (view instanceof Cutout) ((Cutout)view).update(forma.prop(node, "clip-path"));
        if (forma.has(node, "opacity")) view.setAlpha(Forma.number(forma.prop(node, "opacity")));
        if (forma.has(node, "border-width") && "border-box".equals(forma.prop(node, "box-sizing"))) {
            int edge = px(node, "border-width");
            int side = dp(Native.paddingX(node)), vertical = dp(Native.padding(node));
            view.setPadding(side + edge, dp(Native.paddingTop(node)) + edge, side + edge, vertical + edge);
        }
        if (Native.absolute(node) == 0) return;
        String width = forma.prop(node, "width");
        if (width.endsWith("%")) {
            int parent = Native.parent(node);
            int w = dp(Native.width(parent)), h = dp(Native.height(parent));
            FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams)view.getLayoutParams();
            view.setScaleX(1);
            lp.width = Math.round(w * fraction(width));
            lp.height = Math.round(h * fraction(forma.prop(node, "height")));
            lp.leftMargin = Math.round(w * fraction(forma.prop(node, "left")));
            lp.topMargin = Math.round(h * fraction(forma.prop(node, "top")));
            view.setLayoutParams(lp);
        }
    }

    // Skip rebinding paragraphs and scroll windows on every 16 ms tick.
    void animate() {
        if (prose != null && prose.getVisibility() == View.VISIBLE) {
            boolean changed = false;
            for (int i : balls) {
                View view = views[i];
                FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams)view.getLayoutParams();
                int x = lp.leftMargin, y = lp.topMargin;
                layout.update(i, view, forma);
                changed |= x != lp.leftMargin || y != lp.topMargin;
            }
            if (changed) prose.requestLayout();
        }
        for (int i : rows) if (views[i].getVisibility() == View.VISIBLE) {
            TextView row = (TextView)views[i];
            String text = decode(Native.text(i));
            if (!TextUtils.equals(text, row.getText())) row.setText(text);
        }
    }

    private final class Cutout extends FrameLayout {
        private final Path clip = new Path();
        private String path = "";
        Cutout() { super(main); }
        void update(String value) {
            if (value.equals(path)) return;
            path = value;
            clip.rewind();
            if (value.startsWith("path(")) {
                Svg.pathData(clip, value.substring(5));
                Matrix matrix = new Matrix();
                matrix.setScale(density, density);
                clip.transform(matrix);
            }
            invalidate();
        }
        @Override public void draw(Canvas canvas) {
            int save = canvas.save();
            if (!clip.isEmpty()) canvas.clipPath(clip);
            super.draw(canvas);
            canvas.restoreToCount(save);
        }
    }

    // The provider has already split these lines using the bundled font's
    // advance and kern tables. Preserve spaces and never wrap the ASCII rows.
    private final class Typeset extends TextView {
        private final int node;
        private String[] lines = new String[0];
        private float line;

        Typeset(int node) {
            super(main);
            this.node = node;
        }

        @Override protected void onMeasure(int w, int h) {
            lines = getText().toString().split("\n");
            line = Math.max(1, density * Forma.number(forma.prop(node, "line-height")));
            setMeasuredDimension(MeasureSpec.getSize(w), resolveSize(Math.round(line * lines.length), h));
        }

        @Override protected void onDraw(Canvas canvas) {
            var paint = getPaint();
            paint.setColor(getCurrentTextColor());
            float baseline = (line - paint.ascent() - paint.descent()) / 2;
            for (String text : lines) {
                canvas.drawText(text, 0, baseline, paint);
                baseline += line;
            }
        }
    }

    // The card slots in C are an upper bound. Create Android views just
    // for the visible projection and reuse their text widgets on a scroll.
    final class Deck extends FrameLayout {
        final ViewGroup cards;
        final int node, end;
        final boolean wall;

        Deck(int node, boolean wall) {
            super(main);
            this.node = node;
            this.wall = wall;
            int i = node + 1;
            while (i < views.length && Native.parent(i) >= node) i++;
            end = i;
            if (wall) cards = new FrameLayout(main);
            else {
                LinearLayout column = new LinearLayout(main);
                column.setOrientation(LinearLayout.VERTICAL);
                cards = column;
            }
            addView(cards, MATCH_PARENT, wall ? MATCH_PARENT : WRAP_CONTENT);
        }

        void bind() {
            int mounted = 0;
            for (int i = node + 1; i < end; i++) {
                if (Native.parent(i) != node || Native.visible(i) == 0) continue;
                Card card = (Card)cards.getChildAt(mounted);
                if (card == null) {
                    card = new Card(i);
                    cards.addView(card);
                }
                card.bind(i);
                if (wall) {
                    FrameLayout.LayoutParams lp = new FrameLayout.LayoutParams(
                            dp(Native.width(i)), dp(Native.height(i)), Gravity.LEFT | Gravity.TOP);
                    lp.leftMargin = px(i, "left");
                    lp.topMargin = px(i, "top");
                    card.setLayoutParams(lp);
                } else {
                    LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT);
                    if (mounted > 0) lp.topMargin = dp(Native.gap(node));
                    card.setLayoutParams(lp);
                }
                mounted++;
            }
            if (mounted < cards.getChildCount()) cards.removeViews(mounted, cards.getChildCount() - mounted);
        }
    }

    private final class Card extends LinearLayout {
        Card(int node) {
            super(main);
            setOrientation(VERTICAL);
            for (int i = node + 1; i < views.length && Native.parent(i) == node; i++) {
                View child;
                if (Native.kind(i) == Native.TEXT) {
                    TextFlow text = new TextFlow(main, i, forma, false);
                    text.setTextSize(TypedValue.COMPLEX_UNIT_DIP, Native.fontSize(i));
                    text.getPaint().setSubpixelText(true);
                    fonts.prepare(i, text);
                    child = text;
                } else child = new View(main);
                addView(child, MATCH_PARENT, Native.height(i) > 0 ? dp(Native.height(i)) : WRAP_CONTENT);
            }
        }

        void bind(int node) {
            setTag(decode(Native.id(node)));
            forma.apply(node, this);
            int border = px(node, "border-width");
            int padding = Native.padding(node);
            setPadding(dp(Native.paddingX(node)) + border, dp(Native.paddingTop(node)) + border,
                    px(node, "padding-right") + border, dp(padding) + border);
            for (int j = 0; j < getChildCount(); j++) {
                if (!(getChildAt(j) instanceof TextView)) continue;
                TextView text = (TextView)getChildAt(j);
                int i = node + j + 1;
                forma.apply(i, text);
                fonts.update(i, text);
                String value = decode(Native.text(i));
                if (!TextUtils.equals(value, text.getText())) text.setText(value);
            }
        }
    }

    // Give the inner wall the vertical gesture until it hits an edge.
    final class Window extends ScrollView {
        final LinearLayout content = new LinearLayout(main);
        private float previous;

        Window(int node) {
            super(main);
            content.setOrientation(LinearLayout.VERTICAL);
            addView(content, MATCH_PARENT, WRAP_CONTENT);
            setOnScrollChangeListener((view, x, y, lastX, lastY) -> {
                if (getVisibility() != VISIBLE || y == lastY) return;
                Runnable send = () -> {
                    if (getVisibility() != VISIBLE || y != getScrollY()) return;
                    Native.clock();
                    if (Native.scroll(node, 0, Math.max(y, 0) / density) != 0) main.refreshRows();
                };
                if (isInLayout()) post(send);
                else send.run();
            });
        }

        @Override public boolean dispatchTouchEvent(MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) getParent().requestDisallowInterceptTouchEvent(true);
            if (action == MotionEvent.ACTION_MOVE && !canScrollVertically(event.getY() < previous ? 1 : -1))
                getParent().requestDisallowInterceptTouchEvent(false);
            previous = event.getY();
            return super.dispatchTouchEvent(event);
        }
    }
}
