package dev.exact.c23;

import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.Configuration;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.fonts.Font;
import android.graphics.fonts.FontFamily;
import android.os.SystemClock;
import android.util.Log;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.animation.Interpolator;
import android.widget.FrameLayout;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.util.HashMap;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static dev.exact.c23.Forma.number;
import static dev.exact.c23.Native.decode;

// A positioned variable-font row is a single line drawn on the Android
// canvas. The viewport and pointer events use Contract pixels (Android dp).
final class VariableType {
    private final Runnable refresh;
    private final Context context;
    private final float density;
    private final boolean responsive;
    private final HashMap<String, Typeface> fonts = new HashMap<>();
    private final HashMap<Integer, Transform> transforms = new HashMap<>();
    private int width, height;
    private boolean reduced;

    VariableType(View page, Runnable refresh) {
        context = page.getContext();
        this.refresh = refresh;
        density = context.getResources().getDisplayMetrics().density;
        responsive = Native.wantsViewport() != 0;
        if (responsive) {
            Configuration c = context.getResources().getConfiguration();
            resize(c.screenWidthDp, c.screenHeightDp);
        }
        if (Native.faceCount() > 1) return; // The static family loader owns multi-face sets.
        for (int j = 0; j < Native.faceCount(); j++) {
            String family = decode(Native.faceName(j));
            byte[] bytes = Native.faceData(j);
            if (bytes == null) continue;
            try {
                ByteBuffer buffer = ByteBuffer.allocateDirect(bytes.length);
                buffer.put(bytes).flip();
                Font font = new Font.Builder(buffer).build();
                FontFamily familyFont = new FontFamily.Builder(font).build();
                fonts.put(family, new Typeface.CustomFallbackBuilder(familyFont).build());
            } catch (IOException | IllegalArgumentException e) {
                Log.w("Exact", "Cannot load font " + family, e);
                fonts.put(family, Typeface.DEFAULT);
            }
        }
    }

    boolean viewport(int w, int h) {
        return responsive && resize(Math.round(w / density), Math.round(h / density));
    }

    private boolean resize(int w, int h) {
        boolean off = !ValueAnimator.areAnimatorsEnabled();
        if (w <= 0 || h <= 0 || (width == w && height == h && reduced == off)) return false;
        Configuration c = context.getResources().getConfiguration();
        boolean tv = (c.uiMode & Configuration.UI_MODE_TYPE_MASK) == Configuration.UI_MODE_TYPE_TELEVISION;
        int pointer = tv ? 2 : c.touchscreen == Configuration.TOUCHSCREEN_NOTOUCH ? 0 : 1;
        if (Native.viewport(w, h, off ? 1 : 0, pointer) == 0) return false;
        width = w;
        height = h;
        reduced = off;
        return true;
    }

    View row(int i, Forma forma) {
        if (fonts.isEmpty() || Native.kind(i) != Native.TEXT || Native.absolute(i) == 0) return null;
        Typeface face = fonts.get(forma.prop(i, "font-family"));
        return face == null ? null : new Row(context, face);
    }

    void attach(int i, View view, Forma forma) {
        if (!fonts.isEmpty() && (forma.prop(i, "left").endsWith("%") || forma.prop(i, "top").endsWith("%")))
            view.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> placeGrid(i, v, forma));
        int mask = Native.eventMask(i);
        if (mask == 0) return;
        if ((mask & 32) != 0) view.setOnTouchListener(new TextFlow.Pan(i, density, refresh));
        if ((mask & 16) != 0) {
            view.setFocusableInTouchMode(true);
            view.setOnKeyListener((v, code, event) -> {
                String key = keyName(code);
                if (key == null) return false;
                if (event.getAction() == KeyEvent.ACTION_DOWN &&
                        Native.key(i, key, event.isShiftPressed() ? 1 : 0) != 0) refresh.run();
                return true;
            });
        }
        if ((mask & 15) != 0) view.setOnTouchListener((v, e) -> {
            int action = e.getActionMasked();
            int kind = action == MotionEvent.ACTION_DOWN ? 1 : action == MotionEvent.ACTION_MOVE ? 2
                    : action == MotionEvent.ACTION_UP ? 4 : action == MotionEvent.ACTION_CANCEL ? 8 : 0;
            if (kind == 1) {
                if (v.isFocusableInTouchMode()) v.requestFocus();
                v.getParent().requestDisallowInterceptTouchEvent(true);
            }
            if ((mask & kind) != 0 && Native.pointer(i, kind, e.getX() / density, e.getY() / density) != 0)
                refresh.run();
            if (kind == 4 || kind == 8) v.getParent().requestDisallowInterceptTouchEvent(false);
            return true;
        });
    }

    private static String keyName(int code) {
        if (code == KeyEvent.KEYCODE_DPAD_LEFT) return "ArrowLeft";
        if (code == KeyEvent.KEYCODE_DPAD_RIGHT) return "ArrowRight";
        if (code == KeyEvent.KEYCODE_DPAD_UP) return "ArrowUp";
        if (code == KeyEvent.KEYCODE_DPAD_DOWN) return "ArrowDown";
        if (code == KeyEvent.KEYCODE_MOVE_HOME) return "Home";
        return null;
    }

    private static float percent(String value) {
        return value.endsWith("%") ? number(value.substring(0, value.length() - 1)) : 0;
    }

    private void placeGrid(int i, View view, Forma forma) {
        View p = (View) view.getParent();
        if (p == null) return;
        String left = forma.prop(i, "left"), top = forma.prop(i, "top");
        if (left.endsWith("%"))
            view.setTranslationX(percent(left) * (p.getWidth() - p.getPaddingLeft() - p.getPaddingRight()) / 100);
        if (top.endsWith("%"))
            view.setTranslationY(percent(top) * (p.getHeight() - p.getPaddingTop() - p.getPaddingBottom()) / 100);
    }

    private int pixels(String value) { return Math.round(number(value) * density); }

    void update(int i, View view, Forma forma) {
        if (width == 0 && fonts.isEmpty() && !forma.hasInlineOffset(i)) return;
        String extent = forma.prop(i, "width");
        if (extent.endsWith("%")) {
            view.setPivotX(0);
            view.setScaleX(percent(extent) / 100);
        }
        if (forma.has(i, "padding") || forma.has(i, "padding-top")) {
            int x = Math.round(Native.paddingX(i) * density);
            int y = Math.round(Native.paddingTop(i) * density);
            int bottom = forma.has(i, "padding-bottom") ? pixels(forma.prop(i, "padding-bottom"))
                    : Math.round(Native.padding(i) * density);
            view.setPadding(x, y, x, bottom);
        }
        if (Native.absolute(i) == 0 && view.getLayoutParams() != null) {
            var lp = view.getLayoutParams();
            int w = extent.endsWith("px") ? pixels(extent) : lp.width;
            String height = forma.prop(i, "height");
            int h = height.endsWith("px") ? pixels(height) : lp.height;
            if (lp.width != w || lp.height != h) {
                lp.width = w;
                lp.height = h;
                view.setLayoutParams(lp);
            }
        }
        String state = forma.prop(i, "aria-valuetext");
        if (!state.isEmpty()) view.setStateDescription(state);
        if (Native.absolute(i) == 0 || Native.inset(i) != 0) return;
        FrameLayout.LayoutParams lp = (FrameLayout.LayoutParams) view.getLayoutParams();
        String right = forma.prop(i, "right"), bottom = forma.prop(i, "bottom");
        int w = Native.width(i) > 0 ? Math.round(Native.width(i) * density) : MATCH_PARENT;
        int h = Native.height(i) > 0 ? Math.round(Native.height(i) * density) : MATCH_PARENT;
        if (view instanceof Row) {
            Row row = (Row) view;
            row.sync(i, forma, density);
            h = row.line;
            ((ViewGroup) view.getParent()).setClipChildren(false);
        }
        int gravity = (right.isEmpty() ? Gravity.LEFT : Gravity.RIGHT) | (bottom.isEmpty() ? Gravity.TOP : Gravity.BOTTOM);
        int x = pixels(forma.prop(i, "left")), y = pixels(forma.prop(i, "top"));
        int r = pixels(right), b = pixels(bottom);
        if (lp.width != w || lp.height != h || lp.gravity != gravity || lp.leftMargin != x ||
                lp.topMargin != y || lp.rightMargin != r || lp.bottomMargin != b) {
            lp.width = w;
            lp.height = h;
            lp.gravity = gravity;
            lp.setMargins(x, y, r, b);
            view.setLayoutParams(lp);
        }
        // A direction change can move the anchor without remeasuring anything.
        if (forma.hasInlineOffset(i)) forma.placeInlineOffset(i, view);
        String translate = forma.prop(i, "translate");
        if (!translate.isEmpty()) {
            String[] pair = translate.split("\\s+");
            transforms.computeIfAbsent(i, k -> new Transform()).set(view, number(pair[0]) * density,
                    pair.length > 1 ? number(pair[1]) * density : 0, number(forma.prop(i, "scale")),
                    reduced ? "" : forma.prop(i, "transition"));
        }
    }

    private static final class Transform {
        private float lastX, lastY, lastScale;
        private boolean moving;
        void set(View view, float x, float y, float scale, String transition) {
            boolean move = lastX != x || lastY != y;
            boolean zoom = lastScale != scale;
            if (!move && !zoom) return;
            if (lastScale == 0) transition = "";
            if (moving && !transition.startsWith("translate ")) {
                view.animate().cancel();
                moving = false;
            }
            if (move) {
                if (transition.startsWith("translate ")) {
                    moving = true;
                    view.animate().translationX(x).translationY(y);
                } else {
                    view.setTranslationX(x);
                    view.setTranslationY(y);
                }
            }
            if (zoom) {
                if (transition.contains("scale ")) {
                    view.animate().scaleX(scale).scaleY(scale);
                } else {
                    view.setScaleX(scale);
                    view.setScaleY(scale);
                }
            }
            if (!transition.isEmpty()) {
                String[] parts = transition.split(", ", 2)[0].split(" ", 3);
                if (parts.length == 3)
                    view.animate().setDuration(Motion.millis(parts[1])).setInterpolator(Motion.easing(parts[2]));
            }
            lastX = x;
            lastY = y;
            lastScale = scale;
        }
    }

    // The text contains two identical halves. Measure after changing the
    // axes, so the slide is still seamless after a drag or a resize.
    static final class Row extends View {
        final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG);
        int line;
        float slide;
        private String text = "", animation = "";
        private long start = -1, changed;
        private int delay, duration, arrival, stagger, blend;
        private float fromWeight, fromWidth, fromSlant;
        private float weight, width, slant;
        private float goalWeight, goalWidth, goalSlant;
        private boolean reverse;
        private Interpolator easing = t -> t, transition = t -> t;
        private float initial = 100, distance = -.5f;

        Row(Context context, Typeface face) {
            super(context);
            setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
            paint.setTypeface(face);
            for (int i = 0; i < Native.frameCount(); i++) {
                String key = decode(Native.frameKey(i)), value = decode(Native.frameValue(i));
                if (key.equals("font-weight") && Native.framePercent(i) == 0) initial = number(value);
                if (key.equals("translate") && Native.framePercent(i) == 100)
                    distance = percent(value.split(" ", 2)[0]) / 100;
            }
        }

        private void animate(String declaration) {
            if (animation.equals(declaration)) return;
            animation = declaration;
            duration = arrival = 0;
            start = SystemClock.uptimeMillis();
            // Keep commas inside the cubic-bezier function.
            int split = declaration.indexOf("backwards, ");
            if (split < 0) return;
            String first = declaration.substring(0, split).trim();
            String[] second = declaration.substring(split + "backwards, ".length()).split(" ");
            String[] parts = first.split(" ", 3);
            if (parts.length < 3 || second.length < 6) return;
            int stop = parts[2].lastIndexOf(' ');
            if (stop < 0) return;
            arrival = Motion.millis(parts[1]);
            easing = Motion.easing(parts[2].substring(0, stop));
            stagger = Motion.millis(parts[2].substring(stop + 1));
            duration = Motion.millis(second[1]);
            delay = Motion.millis(second[3]);
            reverse = second[5].equals("reverse");
        }

        void sync(int i, Forma forma, float density) {
            text = decode(Native.text(i));
            paint.setColor(forma.color(i, decode(Native.color(i))));
            float size = number(forma.prop(i, "font-size")) * density;
            paint.setTextSize(size);
            paint.setLetterSpacing(number(forma.prop(i, "letter-spacing")) * density / Math.max(1, size));
            line = Math.max(1, Math.round(size * number(forma.prop(i, "line-height"))));
            animate(forma.prop(i, "animation"));
            float w = number(forma.prop(i, "font-weight")), wd = percent(forma.prop(i, "font-stretch"));
            String[] setting = forma.prop(i, "font-variation-settings").split(" ", 2);
            float sl = setting.length == 2 ? number(setting[1]) : 0;
            String t = forma.prop(i, "transition");
            if (w != goalWeight || wd != goalWidth || sl != goalSlant || t.equals("none")) {
                fromWeight = weight;
                fromWidth = width;
                fromSlant = slant;
                goalWeight = w;
                goalWidth = wd;
                goalSlant = sl;
                changed = SystemClock.uptimeMillis();
                blend = 0;
                if (weight > 0 || t.equals("none")) arrival = 0;
                if (weight > 0 && t.startsWith("font-weight ") && ValueAnimator.areAnimatorsEnabled()) {
                    String[] p = t.split(" ", 3);
                    if (p.length == 3) {
                        blend = Motion.millis(p[1]);
                        transition = Motion.easing(p[2].split(", font-", 2)[0]);
                    }
                }
            }
            invalidate();
        }

        private static float phase(long elapsed, int duration) {
            return Math.max(0, Math.min(1, (float) elapsed / duration));
        }

        @Override protected void onDraw(Canvas canvas) {
            long now = SystemClock.uptimeMillis(), elapsed = now - start;
            float p = blend == 0 ? 1 : transition.getInterpolation(phase(now - changed, blend));
            float w = fromWeight + (goalWeight - fromWeight) * p;
            if (arrival > 0) w = initial + (w - initial) * easing.getInterpolation(phase(elapsed - stagger, arrival));
            float wd = fromWidth + (goalWidth - fromWidth) * p;
            float sl = fromSlant + (goalSlant - fromSlant) * p;
            if (weight != w || width != wd || slant != sl) {
                weight = w;
                width = wd;
                slant = sl;
                paint.setFontVariationSettings("'wght' " + w + ", 'wdth' " + wd + ", 'slnt' " + sl);
            }
            slide = 0;
            if (duration > 0) {
                float fraction = phase((elapsed - delay) % duration, duration);
                slide = (reverse ? 1 - fraction : fraction) * paint.measureText(text) * distance;
            }
            float baseline = (line - paint.ascent() - paint.descent()) * .5f;
            canvas.drawText(text, slide, baseline, paint);
            if (duration > 0 || p < 1) postInvalidateOnAnimation();
        }
    }
}
