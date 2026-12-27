package dev.exact.c23;

import android.content.Context;
import android.graphics.BlurMaskFilter;
import android.graphics.Color;
import android.graphics.ImageDecoder;
import android.graphics.Paint;
import android.graphics.drawable.AnimatedImageDrawable;
import android.os.SystemClock;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.Interpolator;
import android.widget.ImageView;
import android.widget.TextView;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.TreeMap;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import static dev.exact.c23.Forma.number;
import static dev.exact.c23.Native.decode;

final class Motion {
    static final class Image extends ImageView {
        Image(Context context, int node, String fit) {
            super(context);
            setScaleType(fit.equals("cover") ? ScaleType.CENTER_CROP :
                    fit.equals("contain") ? ScaleType.FIT_CENTER : ScaleType.FIT_XY);
            byte[] data = Native.asset(node);
            if (data == null) return;
            try {
                var source = ImageDecoder.createSource(ByteBuffer.wrap(data));
                setImageDrawable(ImageDecoder.decodeDrawable(source));
            } catch (IOException e) {
                Log.w("Exact", "Could not decode embedded image " + node, e);
            }
        }

        @Override public void onVisibilityAggregated(boolean visible) {
            super.onVisibilityAggregated(visible);
            if (getDrawable() instanceof AnimatedImageDrawable) {
                AnimatedImageDrawable image = (AnimatedImageDrawable) getDrawable();
                if (visible) image.start();
                else image.stop();
            }
        }

        @Override protected void onDetachedFromWindow() {
            if (getDrawable() instanceof AnimatedImageDrawable) ((AnimatedImageDrawable) getDrawable()).stop();
            super.onDetachedFromWindow();
        }
    }

    private static float mix(float a, float b, float t) { return a + (b - a) * t; }

    private static int tint(int a, int b, float t) {
        return Color.argb(Math.round(mix(Color.alpha(a), Color.alpha(b), t)),
                Math.round(mix(Color.red(a), Color.red(b), t)),
                Math.round(mix(Color.green(a), Color.green(b), t)),
                Math.round(mix(Color.blue(a), Color.blue(b), t)));
    }

    private static float curve(float a, float b, float p) {
        float q = 1 - p;
        return 3 * p * q * (q * a + p * b) + p * p * p;
    }

    private static Interpolator bezier(float x1, float y1, float x2, float y2) {
        return t -> {
            if (t <= 0 || t >= 1) return t;
            float low = 0, high = 1;
            for (int j = 0; j < 16; j++) {
                float p = (low + high) / 2;
                if (curve(x1, x2, p) < t) low = p;
                else high = p;
            }
            return curve(y1, y2, (low + high) / 2);
        };
    }

    static Interpolator easing(String name) {
        if (name.equals("ease")) return bezier(.25f, .1f, .25f, 1);
        if (name.equals("ease-in")) return bezier(.42f, 0, 1, 1);
        if (name.equals("ease-out")) return bezier(0, 0, .58f, 1);
        if (name.equals("ease-in-out")) return bezier(.42f, 0, .58f, 1);
        if (name.startsWith("cubic-bezier(") && name.endsWith(")")) {
            String[] p = name.substring(13, name.length() - 1).split(",");
            if (p.length == 4) return bezier(number(p[0]), number(p[1]), number(p[2]), number(p[3]));
        }
        if (name.startsWith("steps(") && name.endsWith(")")) {
            int steps = Math.max(1, (int) number(name.substring(6, name.length() - 1)));
            return t -> (float) Math.floor(t * steps) / steps;
        }
        return t -> t;
    }

    static int millis(String value) {
        if (value.endsWith("ms")) return Math.round(number(value.substring(0, value.length() - 2)));
        if (value.endsWith("s")) return Math.round(number(value.substring(0, value.length() - 1)) * 1000);
        return 0;
    }

    private static final class Pose {
        float x, y, rotate, scale = 1;
        Integer color;
        Interpolator timing;

        void set(String key, String value) {
            switch (key) {
                case "translate":
                    String[] pair = value.split("\\s+");
                    x = number(pair[0]);
                    if (pair.length > 1) y = number(pair[1]);
                    break;
                case "rotate":
                    rotate = number(value.endsWith("deg") ? value.substring(0, value.length() - 3) : value);
                    break;
                case "scale": scale = number(value); break;
                case "color":
                case "background-color": color = Color.parseColor(value); break;
                case "animation-timing-function": timing = easing(value); break;
            }
        }
    }

    private static final class Filter {
        private static final Pattern PART = Pattern.compile("([a-z-]+)\\(([^)]+)\\)");
        float blur, gray, dx, dy, radius;
        int shadow;

        Filter(String value) {
            Matcher m = PART.matcher(value);
            while (m.find()) {
                switch (m.group(1)) {
                    case "blur": blur = number(m.group(2)); break;
                    case "grayscale": gray = number(m.group(2)); break;
                    case "drop-shadow":
                        String[] parts = m.group(2).split("\\s+");
                        if (parts.length == 4) {
                            dx = number(parts[0]);
                            dy = number(parts[1]);
                            radius = number(parts[2]);
                            shadow = Color.parseColor(parts[3]);
                        }
                        break;
                }
            }
        }

        // Mask filters use a radius converted by Skia to a Gaussian sigma.
        // CSS specifies sigma directly. Draw on the containing tile's
        // software layer to preserve the blur outside the smaller ink box.
        private static float radius(float sigma) { return Math.max(.01f, (sigma - .5f) * 1.73205f); }

        void apply(View view, Filter next, float t, float density) {
            float sigma = mix(blur, next.blur, t) * density;
            float saturationLoss = mix(gray, next.gray, t);
            Paint paint;
            if (view instanceof Charts.Circle) {
                paint = ((Charts.Circle) view).paint;
            } else {
                Forma.Surface surface = (Forma.Surface) view.getBackground();
                if (surface.filtered == null) surface.filtered = new Paint(Paint.ANTI_ALIAS_FLAG);
                paint = surface.filtered;
                int ink = surface.getColor().getDefaultColor();
                int mono = Math.round(.2126f * Color.red(ink) + .7152f * Color.green(ink) + .0722f * Color.blue(ink));
                paint.setColor(tint(ink, Color.rgb(mono, mono, mono), saturationLoss));
                float spread = mix(radius, next.radius, t) * density;
                if (spread > 0) {
                    int from = shadow == 0 ? next.shadow & 0xffffff : shadow;
                    int to = next.shadow == 0 ? shadow & 0xffffff : next.shadow;
                    paint.setShadowLayer(radius(spread), mix(dx, next.dx, t) * density,
                            mix(dy, next.dy, t) * density, tint(from, to, t));
                } else paint.clearShadowLayer();
            }
            paint.setMaskFilter(sigma > 0 ? new BlurMaskFilter(radius(sigma), BlurMaskFilter.Blur.NORMAL) : null);
            view.invalidate();
        }
    }

    // One clock for all visible tracks. A timer or unrelated render keeps
    // each track's local time. A remounted element starts at zero again.
    static final class Track {
        final View view;
        final String declaration;
        final float density;
        final Interpolator timing;
        final int duration;
        final TreeMap<Integer, Pose> stops;
        boolean infinite, alternate, paused;
        int delay;
        long started = -1;
        String filterText;
        Filter from, to;

        Track(View view, String declaration, TreeMap<Integer, Pose> stops) {
            this.view = view;
            this.declaration = declaration;
            this.stops = stops;
            density = view.getResources().getDisplayMetrics().density;
            String[] fields = declaration.replaceAll(",\\s+", ",").split("\\s+");
            duration = fields.length > 1 ? Math.max(1, millis(fields[1])) : 1;
            timing = easing(fields.length > 2 ? fields[2] : "ease");
            for (int i = 3; i < fields.length; i++) {
                String field = fields[i];
                if (field.equals("infinite")) infinite = true;
                else if (field.equals("alternate")) alternate = true;
                else if (field.equals("paused")) paused = true;
                else if (field.endsWith("s")) delay = millis(field);
            }
        }

        void transition(String filter) {
            if (filter.equals(filterText)) return;
            filterText = filter;
            from = to;
            to = new Filter(filter);
            started = -1;
            if (view.getParent() instanceof ViewGroup) {
                ViewGroup tile = (ViewGroup) view.getParent();
                tile.setClipChildren(false);
                tile.setLayerType(View.LAYER_TYPE_SOFTWARE, null);
            }
            if (from == null) to.apply(view, to, 0, density);
        }

        boolean sample(long elapsed) {
            long time = Math.max(0, (paused ? 0 : elapsed) - delay);
            float phase = time >= duration && !infinite ? 1 : (time % duration) / (float) duration;
            if (alternate && (time / duration) % 2 == 1) phase = 1 - phase;
            if (stops == null) {
                if (from == null) return false;
                from.apply(view, to, timing.getInterpolation(phase), density);
            } else {
                float at = phase * 100;
                var a = stops.floorEntry((int) at);
                if (a == null) a = stops.firstEntry();
                var b = stops.higherEntry(a.getKey());
                if (b == null) b = a;
                float t = a == b ? 0 : (at - a.getKey()) / (b.getKey() - a.getKey());
                Pose start = a.getValue(), end = b.getValue();
                t = (start.timing == null ? timing : start.timing).getInterpolation(t);
                view.setTranslationX(mix(start.x, end.x, t) * density);
                view.setTranslationY(mix(start.y, end.y, t) * density);
                view.setRotation(mix(start.rotate, end.rotate, t));
                float scale = mix(start.scale, end.scale, t);
                view.setScaleX(scale);
                view.setScaleY(scale);
                if (start.color != null && end.color != null) {
                    int color = tint(start.color, end.color, t);
                    if (view instanceof TextView) ((TextView) view).setTextColor(color);
                    else if (view.getBackground() instanceof Forma.Surface)
                        ((Forma.Surface) view.getBackground()).setColor(color);
                }
            }
            return !paused && (infinite || time < duration);
        }
    }

    private final View root;
    private final Runnable refresh;
    private final Runnable[] timers;
    private final int[] timerTokens;
    private final Track[] byNode;
    private final ArrayList<Track> running = new ArrayList<>();
    private final HashMap<String, TreeMap<Integer, Pose>> rules = new HashMap<>();
    private final Runnable frame = this::draw;
    private boolean queued, started, destroyed, resumed;

    Motion(View root, int count, Runnable refresh) {
        this.root = root;
        this.refresh = refresh;
        timers = new Runnable[Native.timerCount()];
        timerTokens = new int[timers.length];
        byNode = new Track[count];
    }

    private TreeMap<Integer, Pose> rule(String declaration) {
        String name = declaration.split(" ", 2)[0];
        if (rules.isEmpty()) {
            int count = Native.frameCount();
            for (int j = 0; j < count; j++) {
                var stops = rules.computeIfAbsent(decode(Native.frameName(j)), k -> new TreeMap<>());
                Pose pose = stops.computeIfAbsent(Native.framePercent(j), k -> new Pose());
                pose.set(decode(Native.frameKey(j)), decode(Native.frameValue(j)).trim());
            }
            // A 'to' declaration alone starts at the identity transform.
            for (var stops : rules.values()) stops.putIfAbsent(0, new Pose());
        }
        return rules.get(name);
    }

    void hide(int node) {
        if (byNode[node] == null) return;
        running.remove(byNode[node]);
        byNode[node] = null;
    }

    void update(int node, View view, Forma forma) {
        String transition = forma.prop(node, "transition");
        boolean filter = transition.startsWith("filter ");
        if ((!filter && view instanceof Charts.Shape) || view instanceof Svg) return;
        String declaration = filter ? transition : forma.prop(node, "animation");
        if (declaration.isEmpty() || declaration.equals("none")) {
            hide(node);
            return;
        }
        Track track = byNode[node];
        if (track == null || !declaration.equals(track.declaration)) {
            hide(node);
            var stops = filter ? null : rule(declaration);
            if (!filter && stops == null) return;
            track = new Track(view, declaration, stops);
            byNode[node] = track;
            if (forma.prop(node, "transform-origin").equals("0% 0%")) {
                view.setPivotX(0);
                view.setPivotY(0);
            }
            if (!filter && track.sample(0)) running.add(track);
        } else if (track.paused) {
            track.sample(0);
        }
        if (filter) {
            track.transition(forma.prop(node, "filter"));
            if (track.from != null && !running.contains(track)) running.add(track);
        }
    }

    void schedule() {
        if (started && resumed) timers();
        requestFrame();
    }

    void resume() {
        resumed = true;
        if (started) timers();
        requestFrame();
    }

    void pause() {
        resumed = false;
        root.removeCallbacks(frame);
        queued = false;
        for (int j = 0; j < timers.length; j++) {
            if (timers[j] != null) root.removeCallbacks(timers[j]);
            timers[j] = null;
        }
    }

    private void requestFrame() {
        if (queued || destroyed || !resumed || (running.isEmpty() && (started || timers.length == 0))) return;
        queued = true;
        root.postOnAnimation(frame);
    }

    private void draw() {
        queued = false;
        if (destroyed) return;
        long now = SystemClock.uptimeMillis();
        for (int i = running.size() - 1; i >= 0; i--) {
            Track track = running.get(i);
            if (track.started < 0) track.started = now;
            if (!track.sample(now - track.started)) running.remove(i);
        }
        if (!started) {
            started = true;
            timers();
        }
        requestFrame();
    }

    // Arm after the first frame callback. A 1 ms task can then transition
    // from the already painted filter instead of skipping its initial state.
    private void timers() {
        for (int j = 0; j < timers.length; j++) {
            int delay = Native.timerDelay(j);
            int token = Native.timerToken(j);
            // A keyed task restarts only when its key changes, even if
            // another source rendered in the middle of its waiting period.
            if (timers[j] != null && (delay < 0 || token != timerTokens[j])) {
                root.removeCallbacks(timers[j]);
                timers[j] = null;
            }
            if (delay >= 0 && timers[j] == null) {
                int slot = j;
                timerTokens[j] = token;
                timers[j] = () -> {
                    timers[slot] = null;
                    Native.clock();
                    if (!destroyed && Native.timerToken(slot) == token && Native.timerFire(slot) != 0)
                        refresh.run();
                };
                root.postDelayed(timers[j], delay);
            }
        }
    }

    void destroy() {
        destroyed = true;
        root.removeCallbacks(frame);
        for (Runnable timer : timers) if (timer != null) root.removeCallbacks(timer);
        running.clear();
    }
}
