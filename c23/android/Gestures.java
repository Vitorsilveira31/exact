package dev.exact.c23;

import android.animation.ValueAnimator;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.drawable.BitmapDrawable;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewConfiguration;
import android.view.ViewGroup;
import android.widget.ScrollView;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import static dev.exact.c23.Native.decode;

/** Track contact in display coordinates, even when the view under the finger
 * moves. Authored positions, sizes and gesture velocities use logical pixels.
 * The C actions choose the final state after the release. */
final class Gestures {
    private static final int LEFT = 1, RIGHT = 2, PHOTO = 3, DOUBLE = 4, HOLD = 5,
            PAN = 6, HEIGHT = 7, SHEET = 8;
    private final View page;
    private final View[] views;
    private final Forma style;
    private final Runnable refresh;
    private final float density, slop, doubleTapSlop;
    private final ArrayList<Integer> lists = new ArrayList<>();
    private final Track[] tracks;
    private Grip moving;

    Gestures(View page, View[] views, Forma style, Runnable refresh) {
        this.page = page;
        this.views = views;
        this.style = style;
        this.refresh = refresh;
        tracks = new Track[views.length];
        // Discover reorder destinations before Main chooses each list's view.
        // Unrelated virtual lists still use their windowed adapter.
        for (int i = 0; i < views.length; i++) {
            if (style.has(i, "reorderGroup") && Native.listRows(i) != 0 && !lists.contains(i)) lists.add(i);
            if (style.has(i, "reorderFor")) {
                int list = source(i);
                if (list >= 0 && !lists.contains(list)) lists.add(list);
            }
        }
        density = page.getResources().getDisplayMetrics().density;
        ViewConfiguration cfg = ViewConfiguration.get(page.getContext());
        slop = cfg.getScaledTouchSlop() / density;
        doubleTapSlop = cfg.getScaledDoubleTapSlop() / density;
    }

    boolean reorders(int node) { return lists.contains(node); }

    private int source(int grip) {
        int row = Native.parent(grip);
        int list = row < 0 ? -1 : Native.parent(row);
        return list >= 0 && Native.listRows(list) != 0
                && style.prop(grip, "reorderFor").equals(decode(Native.domId(list))) ? list : -1;
    }

    void attach(int i, View view) {
        if (style.has(i, "gesture")) {
            Track track = tracks[i] = new Track(i, view, style.prop(i, "gesture"));
            view.setOnTouchListener(track);
        } else if (style.has(i, "reorderFor")) {
            int src = source(i);
            if (src >= 0) view.setOnTouchListener(new Grip(Native.parent(i), src));
        } else if (view instanceof ScrollView) {
            for (int p = Native.parent(i); p >= 0; p = Native.parent(p)) {
                Track ancestor = tracks[p];
                if (ancestor != null && ancestor.handoff) {
                    view.setOnTouchListener(ancestor);
                    break;
                }
            }
        }
    }

    void sync() {
        for (Track track : tracks) if (track != null) track.settle(true);
        if (moving != null && Native.visible(moving.row) == 0) moving.stop();
    }

    void pause() {
        if (moving != null) moving.stop();
        for (Track track : tracks) if (track != null) {
            track.stop();
            track.settle(false);
        }
    }

    private static float parameter(String spec, String name, float fallback) {
        Matcher m = Pattern.compile("\\b" + name + "=([-+.0-9]+)").matcher(spec);
        return m.find() ? Forma.number(m.group(1)) : fallback;
    }

    private static float[] stops(String spec) {
        Matcher match = Pattern.compile("(?:detents=|detents\\(translate,)([-+.0-9 ,]+)").matcher(spec);
        if (!match.find()) return new float[]{0};
        String[] parts = match.group(1).trim().split("[ ,]+");
        float[] stops = new float[parts.length];
        for (int j = 0; j < parts.length; j++) stops[j] = Forma.number(parts[j]);
        Arrays.sort(stops);
        return stops;
    }

    private static float limit(float v, float min, float max) {
        return Math.max(min, Math.min(max, v));
    }

    private final class Track implements View.OnTouchListener {
        final int node;
        final View view;
        final boolean handoff;
        final float knee, commit, resistance, minimum, maximum;
        final float[] stops;
        final long holdDelay;
        boolean tracking, moved, held, ready;
        float startX, startY, x, y, scale, prevX, prevY, span, vx, vy, vs, downX, downY;
        float height, tapX, tapY;
        float swipeTarget;
        byte[] swipeRow;
        long previousTime, tapped;
        ValueAnimator animator;
        ScrollView child;
        int mask;

        Track(int node, View view, String spec) {
            this.node = node;
            this.view = view;
            handoff = spec.contains("scroll=handoff");
            knee = parameter(spec, "knee", 64);
            commit = parameter(spec, "commit", Float.NaN);
            resistance = parameter(spec, "resistance", 0.2f);
            holdDelay = Math.round(parameter(spec, "duration", .5f) * 1000);
            stops = stops(spec);
            boolean photo = spec.contains("photo-transform");
            minimum = parameter(spec, photo ? "min-scale" : "min", photo ? .5f : stops[0]);
            maximum = parameter(spec, photo ? "max-scale" : "max", photo ? 4 : stops[stops.length - 1]);
        }

        boolean handles(int kind) { return (mask & (1 << kind)) != 0; }

        private void setHeight(float value) {
            int h = Math.round(value * density);
            if (view.getLayoutParams().height != h) {
                view.getLayoutParams().height = h;
                view.requestLayout();
            }
        }

        private void paint(float tx, float ty, float zoom, float h) {
            view.setTranslationX(tx * density);
            view.setTranslationY(ty * density);
            view.setScaleX(zoom);
            view.setScaleY(zoom);
            if (handles(HEIGHT)) setHeight(h);
        }

        void settle(boolean animate) {
            mask = Native.gestureMask(node);
            boolean shown = Native.visible(node) != 0;
            if (!shown) stop();
            if (shown && (handles(LEFT) || handles(RIGHT)) && style.simpleColors
                    && view.getParent() instanceof ViewGroup) {
                // The canvas clips translated content at the box edge, including padding.
                ((ViewGroup) view.getParent()).setClipToPadding(false);
            }
            // A committed swipe belongs to this mount and keyed item. A recycled
            // slot must never move the next item into the deleted one's position.
            if (swipeRow != null && (!shown || !Arrays.equals(swipeRow, Native.rowKey(node)))) {
                swipeRow = null;
                animate = false;
            }
            if (tracking) return;
            String[] xy = style.prop(node, "translate").split("\\s+");
            float tx = swipeRow == null ? Forma.number(xy[0]) : swipeTarget;
            float ty = xy.length > 1 ? Forma.number(xy[1]) : 0;
            float zoom = style.has(node, "scale") ? Forma.number(style.prop(node, "scale")) : 1;
            float h = Forma.number(style.prop(node, "height"));
            float ox = view.getTranslationX() / density, oy = view.getTranslationY() / density;
            float os = view.getScaleX(), oh = view.getLayoutParams().height / density;
            if (animator != null) animator.cancel();
            if (animate && ready && shown && ValueAnimator.areAnimatorsEnabled()
                    && (tx != ox || ty != oy || zoom != os || (handles(HEIGHT) && h != oh))) {
                animator = ValueAnimator.ofFloat(0, 1);
                animator.setDuration(350);
                animator.setInterpolator(t -> t == 1 ? 1
                        : (float)(1 - Math.exp(-7 * t) * (Math.cos(8 * t) + .875 * Math.sin(8 * t))));
                animator.addUpdateListener(a -> {
                    float q = (float)a.getAnimatedValue();
                    paint(ox + (tx - ox) * q, oy + (ty - oy) * q,
                            os + (zoom - os) * q, oh + (h - oh) * q);
                });
                animator.start();
            } else paint(tx, ty, zoom, h);
            ready = shown;
        }

        private void send(int kind) {
            send(kind, x, y);
        }

        private void send(int kind, float offsetX, float offsetY) {
            Native.clock();
            if (Native.gesture(node, kind, offsetX, offsetY, scale, vx, vy, vs) != 0) refresh.run();
            else settle(true);
        }

        // Android has already mapped the last lift through view transforms.
        // A descendant ScrollView can also be forwarding a handoff gesture.
        private void doubleTap(View target, MotionEvent event) {
            float[] point = {event.getX(), event.getY()};
            if (target != view) {
                Matrix local = new Matrix();
                target.transformMatrixToGlobal(local);
                view.transformMatrixToLocal(local);
                local.mapPoints(point);
            }
            send(DOUBLE, (point[0] - style.paddingEdge(node, "left")) / density,
                    (point[1] - style.paddingEdge(node, "top")) / density);
        }

        private final Runnable hold = () -> {
            if (!tracking || moved) return;
            held = true;
            send(HOLD);
        };

        void stop() {
            view.removeCallbacks(hold);
            if (animator != null) animator.cancel();
            tracking = false;
            child = null;
        }

        private float nearest(float value, float velocity) {
            float goal = value + limit(velocity * .08f, -40, 40);
            float best = stops[0];
            for (float stop : stops) if (Math.abs(goal - stop) < Math.abs(goal - best)) best = stop;
            return best;
        }

        private void sample(MotionEvent e, boolean reset) {
            int a = 0, b = e.getPointerCount() > 1 ? 1 : 0;
            if (e.getActionMasked() == MotionEvent.ACTION_POINTER_UP) {
                a = b = e.getActionIndex() == 0 ? 1 : 0;
            }
            float ax = e.getRawX(a) / density, ay = e.getRawY(a) / density;
            float bx = e.getRawX(b) / density, by = e.getRawY(b) / density;
            float cx = (ax + bx) / 2, cy = (ay + by) / 2;
            float nextSpan = (float)Math.hypot(ax - bx, ay - by);
            float dx = cx - prevX, dy = cy - prevY;
            long elapsed = e.getEventTime() - previousTime;
            prevX = cx;
            prevY = cy;
            previousTime = e.getEventTime();
            if (reset) {
                span = nextSpan;
                return;
            }
            // Android starts a one-finger transform at the first contact past
            // touch slop. The first pinch sample already changes the span.
            if (!moved && handles(PHOTO) && nextSpan == 0) {
                moved = Math.hypot(cx - downX, cy - downY) >= slop;
                return;
            }
            if (Math.hypot(cx - downX, cy - downY) >= slop || nextSpan > 0) moved = true;
            float oldScale = scale;
            if (handles(PHOTO) && span > 0 && nextSpan > 0) {
                scale = limit(scale * nextSpan / span, minimum, maximum);
            }
            span = nextSpan;
            if (elapsed > 0 && (dx != 0 || dy != 0 || scale != oldScale || elapsed > 80)) {
                float hz = 1000f / elapsed;
                vx = dx * hz;
                vy = dy * hz;
                vs = (scale - oldScale) * hz;
            }
            if (child != null && (dy > 0 && child.getScrollY() > 0 || dy < 0 && y + dy < minimum)) {
                // Only the distance left over after opening the sheet scrolls
                // its contents. Reverse the order on a downward drag.
                int before = child.getScrollY();
                float scroll = dy > 0 ? -dy : minimum - y - dy;
                child.scrollBy(0, Math.round(scroll * density));
                dy += (child.getScrollY() - before) / density;
            }
            x += dx;
            y += dy;
            if (!moved) return;
            if (handles(HOLD) && !held) {
                view.removeCallbacks(hold);
                return;
            }
            if (handles(HEIGHT)) setHeight(limit(height - y, minimum, maximum));
            else if (handles(SHEET)) {
                float bounded = limit(y, minimum, maximum);
                view.setTranslationY((bounded + (y - bounded) * resistance) * density);
            } else if (handles(LEFT) || handles(RIGHT)) {
                // Exact Motion expands the drag bounds to include the caught
                // committed position. Dragging back should track the finger 1:1.
                float edge = limit(x, Math.min(startX, handles(LEFT) ? -knee : 0),
                        Math.max(startX, handles(RIGHT) ? knee : 0));
                view.setTranslationX((edge + (x - edge) * resistance) * density);
            } else paint(x, y, scale, 0);
        }

        @Override public boolean onTouch(View target, MotionEvent e) {
            int action = e.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                if (mask == 0) return false;
                stop();
                tracking = true;
                child = target != view && target instanceof ScrollView ? (ScrollView)target : null;
                target.getParent().requestDisallowInterceptTouchEvent(true);
                held = moved = false;
                vx = vy = vs = 0;
                x = startX = view.getTranslationX() / density;
                y = startY = view.getTranslationY() / density;
                height = view.getHeight() / density;
                scale = view.getScaleX();
                sample(e, true);
                downX = prevX;
                downY = prevY;
                if (handles(HOLD)) view.postDelayed(hold, holdDelay);
                return true;
            }
            if (!tracking) return false;
            if (action == MotionEvent.ACTION_CANCEL) {
                stop();
                settle(true);
                return true;
            }
            sample(e, action == MotionEvent.ACTION_POINTER_UP || action == MotionEvent.ACTION_POINTER_DOWN);
            if (action != MotionEvent.ACTION_UP) return true;
            stop();
            target.getParent().requestDisallowInterceptTouchEvent(false);
            if (!moved) {
                if (handles(DOUBLE)) {
                    if (tapped != 0 && previousTime - tapped <= ViewConfiguration.getDoubleTapTimeout()
                            && Math.hypot(tapX - downX, tapY - downY) <= doubleTapSlop) {
                        tapped = 0;
                        doubleTap(target, e);
                        return true;
                    }
                    tapX = downX;
                    tapY = downY;
                    tapped = previousTime;
                }
                settle(true);
                return true;
            }
            tapped = 0;
            if (handles(PHOTO)) send(PHOTO);
            else if (handles(PAN) && held) send(PAN);
            else if (handles(HEIGHT)) {
                vy = -vy;
                y = nearest(limit(height - y, minimum, maximum), vy);
                send(HEIGHT);
            } else if (handles(SHEET)) {
                y = nearest(limit(y, minimum, maximum), vy);
                send(SHEET);
            } else if ((handles(LEFT) || handles(RIGHT)) && Math.abs(x - startX) > Math.abs(y - startY)) {
                // The knee is the release threshold. The optional commit value
                // is a signed resting position once that threshold is reached.
                int side = x < 0 ? LEFT : RIGHT;
                boolean crossed = Math.abs(x) >= knee && handles(side);
                swipeRow = crossed && !Float.isNaN(commit) ? Native.rowKey(node) : null;
                swipeTarget = side == LEFT ? -Math.abs(commit) : handles(LEFT) ? Math.abs(commit) : commit;
                if (crossed) send(side);
                else settle(true);
            } else settle(true);
            return true;
        }
    }

    // The small reorder lists expose a distinct C node per row. The scroll
    // viewport clips the rows, so the drag preview uses the page overlay.
    private final class Grip implements View.OnTouchListener, Runnable {
        final int row, src;
        final int[] loc = new int[2];
        int originX, originY, anchorX, anchorY, x, y;
        BitmapDrawable ghost;

        Grip(int row, int src) {
            this.row = row;
            this.src = src;
        }

        void stop() {
            page.removeCallbacks(this);
            if (ghost != null) page.getOverlay().remove(ghost);
            ghost = null;
            views[row].setAlpha(1);
            moving = null;
        }

        private void lift() {
            View v = views[row];
            if (v.getWidth() <= 0 || v.getHeight() <= 0) return;
            Bitmap bitmap = Bitmap.createBitmap(v.getWidth(), v.getHeight(), Bitmap.Config.ARGB_8888);
            v.draw(new Canvas(bitmap));
            ghost = new BitmapDrawable(page.getResources(), bitmap);
            ghost.setAlpha(230);
            v.setAlpha(.28f);
            page.getOverlay().add(ghost);
            page.postOnAnimation(this);
        }

        private int destination() {
            String group = style.prop(src, "reorderGroup");
            for (int list : lists) {
                if (list != src && (group.isEmpty() || !group.equals(style.prop(list, "reorderGroup")))) continue;
                if (Native.visible(list) == 0) continue;
                View target = views[list];
                target.getLocationOnScreen(loc);
                if (x >= loc[0] && x < loc[0] + target.getWidth()
                        && y >= loc[1] && y < loc[1] + target.getHeight()) return list;
            }
            return -1;
        }

        @Override public void run() {
            if (moving != this) return;
            int at = destination();
            if (at >= 0) {
                View target = views[at];
                int edge = Math.round(24 * density), step = Math.round(5 * density);
                if (y < loc[1] + edge) target.scrollBy(0, -step);
                if (y > loc[1] + target.getHeight() - edge) target.scrollBy(0, step);
            }
            page.postOnAnimation(this);
        }

        private void drop(int at) {
            byte[] item = Native.rowKey(row), before = new byte[0], previous = new byte[0];
            boolean found = false;
            for (int j = at + 1; j < views.length; j++) {
                if (views[j] == null || Native.parent(j) != at || Native.visible(j) == 0) continue;
                if (j == row) {
                    found = true;
                    continue;
                }
                byte[] key = Native.rowKey(j);
                if (key.length == 0) continue;
                if (found) {
                    previous = key;
                    found = false;
                }
                views[j].getLocationOnScreen(loc);
                if (before.length == 0 && y < loc[1] + views[j].getHeight() / 2) before = key;
            }
            if (at == src && (Math.abs(y - originY) < slop * density || Arrays.equals(before, previous))) return;
            Native.clock();
            if (Native.reorder(at, item, before, Native.domId(src)) != 0) refresh.run();
        }

        @Override public boolean onTouch(View grip, MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                if (moving != null) moving.stop();
                moving = this;
                grip.getParent().requestDisallowInterceptTouchEvent(true);
                views[row].getLocationOnScreen(loc);
                anchorX = loc[0] + views[row].getWidth() / 2;
                anchorY = loc[1] + views[row].getHeight() / 2;
                grip.getLocationOnScreen(loc);
                x = originX = loc[0] + Math.round(event.getX());
                y = originY = loc[1] + Math.round(event.getY());
                return true;
            }
            if (moving != this) return false;
            if (action == MotionEvent.ACTION_CANCEL || event.getPointerCount() > 1) {
                stop();
                return true;
            }
            grip.getLocationOnScreen(loc);
            x = loc[0] + Math.round(event.getX());
            y = loc[1] + Math.round(event.getY());
            if (action == MotionEvent.ACTION_UP) {
                grip.getParent().requestDisallowInterceptTouchEvent(false);
                int at = ghost == null ? -1 : destination();
                stop();
                if (at >= 0) drop(at);
            } else if (Math.hypot(x - originX, y - originY) >= slop * density) {
                if (ghost == null) lift();
                if (ghost != null) {
                    page.getLocationOnScreen(loc);
                    int left = anchorX - loc[0] + x - originX - views[row].getWidth() / 2;
                    int top = anchorY - loc[1] + y - originY - views[row].getHeight() / 2;
                    ghost.setBounds(left, top, left + views[row].getWidth(), top + views[row].getHeight());
                }
            }
            return true;
        }
    }
}
