package dev.exact.c23;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PathMeasure;
import android.os.SystemClock;
import android.view.View;
import android.view.ViewGroup;
import android.widget.ArrayAdapter;
import android.widget.LinearLayout;
import android.widget.ListView;
import java.util.ArrayList;
import java.util.HashMap;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static dev.exact.c23.Forma.number;
import static dev.exact.c23.Native.decode;

// A chart shares the Contract's keyframe table. Geometry is updated only
// on a C render. The Android draw pass samples the clock without JNI.
final class Charts {
    private final HashMap<String, Rule> rules = new HashMap<>();
    private final HashMap<String, Animation> animations = new HashMap<>();

    Charts() {
        int count = Native.frameCount();
        for (int j = 0; j < count; j++) {
            String name = decode(Native.frameName(j));
            Rule rule = rules.computeIfAbsent(name, key -> new Rule());
            String key = decode(Native.frameKey(j));
            float[] stops = rule.values.computeIfAbsent(key, unused -> new float[2]);
            int percent = Native.framePercent(j);
            if (percent == 0 || percent == 100) stops[percent / 100] = number(decode(Native.frameValue(j)));
        }
    }

    private static final class Rule {
        final HashMap<String, float[]> values = new HashMap<>();
    }

    private Animation animation(String text) {
        if (text.isEmpty() || text.equals("none")) return null;
        Animation cached = animations.get(text);
        if (cached != null) return cached;
        String[] parts = text.trim().split("\\s+");
        Rule rule = rules.get(parts[0]);
        if (rule == null) return null;
        Animation parsed = new Animation(rule, parts);
        animations.put(text, parsed);
        return parsed;
    }

    private static final class Animation {
        final Rule rule;
        int duration, delay;
        boolean paused, infinite, easeOut, both;

        Animation(Rule rule, String[] parts) {
            this.rule = rule;
            for (int i = 1; i < parts.length; i++) {
                String word = parts[i];
                if (word.endsWith("ms")) {
                    int ms = (int) number(word.substring(0, word.length() - 2));
                    if (duration == 0) duration = ms;
                    else delay = ms;
                } else if (word.equals("paused")) paused = true;
                else if (word.equals("infinite")) infinite = true;
                else if (word.equals("both")) both = true;
                else if (word.equals("ease-out")) easeOut = true;
            }
        }

        float phase(long elapsed) {
            long local = (paused ? 0 : elapsed) - delay;
            if (local < 0) return both ? 0 : -1;
            if (duration <= 0 || (!infinite && local >= duration)) return 1;
            float fraction = (local % duration) / (float) duration;
            if (!easeOut) return fraction;
            // CSS ease-out = cubic-bezier(0,0,.58,1). Invert x before
            // evaluating y, including the paused negative-delay sample.
            float low = 0, high = 1;
            for (int i = 0; i < 16; i++) {
                float t = (low + high) / 2;
                if (t * t * (1.74f - .74f * t) < fraction) low = t;
                else high = t;
            }
            float t = (low + high) / 2;
            return t * t * (3 - 2 * t);
        }
    }

    // Android only mounts the rows in the viewport. Each position keeps
    // its own tree because the compiled C nodes are addressed by index.
    static final class Rows extends ListView {
        private final ArrayList<View> items = new ArrayList<>();
        private final int estimatedHeight;

        Rows(Context context, int estimate) {
            super(context);
            estimatedHeight = estimate;
            setDivider(null);
            setCacheColorHint(Color.TRANSPARENT);
            setItemsCanFocus(true);
        }

        void addRow(View item, int height) {
            int h = height > 0 || estimatedHeight <= 0 ? height : estimatedHeight;
            item.setLayoutParams(new LayoutParams(MATCH_PARENT, h));
            items.add(item);
        }

        void mount() {
            if (getAdapter() != null) return;
            setAdapter(new ArrayAdapter<View>(getContext(), 0, items) {
                public boolean hasStableIds() { return true; }
                public boolean areAllItemsEnabled() { return false; }
                public boolean isEnabled(int position) { return false; }
                public int getViewTypeCount() { return Math.max(1, items.size()); }
                public int getItemViewType(int position) { return position; }
                public View getView(int position, View recycled, ViewGroup parent) { return items.get(position); }
            });
        }
    }

    // SVG children paint into the same viewport in document order.
    static final class Svg extends LinearLayout {
        Svg(Context context, boolean overflow) {
            super(context);
            setClipChildren(!overflow);
            setClipToPadding(!overflow);
        }

        @Override protected void onMeasure(int width, int height) {
            int w = MeasureSpec.getSize(width), h = MeasureSpec.getSize(height);
            for (int i = 0; i < getChildCount(); i++)
                getChildAt(i).measure(MeasureSpec.makeMeasureSpec(w, MeasureSpec.EXACTLY),
                        MeasureSpec.makeMeasureSpec(h, MeasureSpec.EXACTLY));
            setMeasuredDimension(w, h);
        }

        @Override protected void onLayout(boolean changed, int left, int top, int right, int bottom) {
            for (int i = 0; i < getChildCount(); i++) getChildAt(i).layout(0, 0, right - left, bottom - top);
        }
    }

    abstract static class Shape extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private Animation animation;
        private float left, top, width, height, alpha;
        float strokeWidth;
        int fill, stroke;
        long started;

        Shape(Context context) { super(context); }

        @Override protected void onAttachedToWindow() {
            super.onAttachedToWindow();
            started = SystemClock.uptimeMillis();
        }

        void update(Charts charts, Forma forma, int node, String box) {
            String[] bounds = box.trim().split("[,\\s]+");
            if (bounds.length == 4) {
                left = number(bounds[0]);
                top = number(bounds[1]);
                width = number(bounds[2]);
                height = number(bounds[3]);
            }
            fill = forma.color(node, forma.prop(node, "fill"));
            stroke = forma.color(node, forma.prop(node, "stroke"));
            String line = forma.prop(node, "stroke-width");
            strokeWidth = line.isEmpty() ? 1 : number(line);
            String opacity = forma.prop(node, "opacity");
            alpha = opacity.isEmpty() ? 1 : number(opacity);
            Animation next = charts.animation(forma.prop(node, "animation"));
            // A geometry update must not replay an animation already running.
            if (next != animation) {
                animation = next;
                started = SystemClock.uptimeMillis();
            }
            geometry(forma, node);
            invalidate();
        }

        abstract void geometry(Forma forma, int node);
        abstract void render(Canvas canvas, long elapsed);

        final float sample(String key, float base, long elapsed) {
            if (animation == null) return base;
            float[] values = animation.rule.values.get(key);
            if (values == null) return base;
            float phase = animation.phase(elapsed);
            return phase < 0 ? base : values[0] + phase * (values[1] - values[0]);
        }

        final float opacity(long elapsed) { return sample("opacity", alpha, elapsed); }

        final void ink(Paint.Style style, int color, long elapsed) {
            paint.setStyle(style);
            paint.setColor(color);
            paint.setAlpha(Math.round(Color.alpha(color) * opacity(elapsed)));
            paint.setStrokeWidth(strokeWidth);
        }

        @Override protected void onDraw(Canvas canvas) {
            if (width <= 0 || height <= 0) return;
            long elapsed = SystemClock.uptimeMillis() - started;
            float scale = Math.min(getWidth() / width, getHeight() / height);
            int save = canvas.save();
            canvas.translate((getWidth() - scale * width) / 2, (getHeight() - scale * height) / 2);
            canvas.scale(scale, scale);
            canvas.translate(-left, -top);
            render(canvas, elapsed);
            canvas.restoreToCount(save);
            if (animation != null && !animation.paused &&
                    (animation.infinite || elapsed < animation.delay + animation.duration))
                postInvalidateOnAnimation();
        }
    }

    static final class Circle extends Shape {
        float x, y, radius;

        Circle(Context context) { super(context); }

        @Override void geometry(Forma forma, int node) {
            x = number(forma.prop(node, "cx"));
            y = number(forma.prop(node, "cy"));
            radius = number(forma.prop(node, "r"));
        }

        @Override void render(Canvas canvas, long elapsed) {
            float r = sample("r", radius, elapsed);
            if (r <= 0) return;
            if (fill != Color.TRANSPARENT) {
                ink(Paint.Style.FILL, fill, elapsed);
                canvas.drawCircle(x, y, r, paint);
            }
            if (strokeWidth > 0 && stroke != Color.TRANSPARENT) {
                ink(Paint.Style.STROKE, stroke, elapsed);
                canvas.drawCircle(x, y, r, paint);
            }
        }
    }

    static final class Polyline extends Shape {
        private final Path path = new Path(), drawn = new Path();
        private final PathMeasure measure = new PathMeasure();
        private float pathLength, dash;
        String points = "";

        Polyline(Context context) { super(context); }

        @Override void geometry(Forma forma, int node) {
            pathLength = number(forma.prop(node, "pathLength"));
            dash = number(forma.prop(node, "stroke-dasharray"));
            paint.setStrokeCap(forma.prop(node, "stroke-linecap").equals("round")
                    ? Paint.Cap.ROUND : Paint.Cap.BUTT);
            paint.setStrokeJoin(forma.prop(node, "stroke-linejoin").equals("round")
                    ? Paint.Join.ROUND : Paint.Join.MITER);
            String data = forma.prop(node, "points");
            if (data.equals(points)) return;
            points = data;
            String[] pairs = points.split("[,\\s]+");
            path.rewind();
            for (int i = 0; i + 1 < pairs.length; i += 2) {
                float x = number(pairs[i]), y = number(pairs[i + 1]);
                if (i == 0) path.moveTo(x, y);
                else path.lineTo(x, y);
            }
            measure.setPath(path, false);
        }

        float fraction(long elapsed) {
            if (pathLength <= 0 || dash <= 0) return 1;
            float offset = sample("stroke-dashoffset", 0, elapsed);
            return Math.min(1, Math.max(0, (dash - offset) / pathLength));
        }

        @Override void render(Canvas canvas, long elapsed) {
            ink(Paint.Style.STROKE, stroke, elapsed);
            float fraction = fraction(elapsed);
            if (fraction == 1) canvas.drawPath(path, paint);
            else if (fraction > 0) {
                drawn.rewind();
                if (measure.getSegment(0, measure.getLength() * fraction, drawn, true)) canvas.drawPath(drawn, paint);
            }
        }
    }
}
