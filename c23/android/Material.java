package dev.exact.c23;

import android.R.color;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.graphics.drawable.ShapeDrawable;
import android.graphics.drawable.shapes.PathShape;
import android.os.Build;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.ViewGroup;
import android.view.accessibility.AccessibilityNodeInfo;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.RadioButton;

// The relevant Material rows from kernel/tables/schema.json. The original
// reader maps the same roles in Palette.kt and Legacy.kt.
final class Material {
    private final Context context;
    private final boolean dark;
    final int surface, ink;
    private final int primary, onPrimary, secondary, onSecondary, variant, outline, edge, field;

    Material(Context context, boolean dark) {
        this.context = context;
        this.dark = dark;
        surface = role(color.system_surface_light, color.system_surface_dark, 0xfffef7ff, 0xff141218);
        ink = role(color.system_on_surface_light, color.system_on_surface_dark, 0xff1d1b20, 0xffe6e0e9);
        primary = role(color.system_primary_light, color.system_primary_dark, 0xff6750a4, 0xffd0bcff);
        onPrimary = role(color.system_on_primary_light, color.system_on_primary_dark, 0xffffffff, 0xff381e72);
        secondary = role(color.system_secondary_container_light, color.system_secondary_container_dark,
                0xffe8def8, 0xff4a4458);
        onSecondary = role(color.system_on_secondary_container_light, color.system_on_secondary_container_dark,
                0xff1d192b, 0xffe8def8);
        variant = role(color.system_on_surface_variant_light, color.system_on_surface_variant_dark,
                0xff49454f, 0xffcac4d0);
        outline = role(color.system_outline_variant_light, color.system_outline_variant_dark, 0xffcac4d0, 0xff49454f);
        edge = role(color.system_outline_light, color.system_outline_dark, 0xff79747e, 0xff938f99);
        field = role(color.system_surface_container_highest_light, color.system_surface_container_highest_dark,
                0xffe6e0e9, 0xff36343b);
    }

    private int role(int day, int night, int lightFallback, int darkFallback) {
        if (Build.VERSION.SDK_INT >= 34) return context.getColor(dark ? night : day);
        return dark ? darkFallback : lightFallback;
    }

    private int dp(int n) {
        return Math.round(context.getResources().getDisplayMetrics().density * n);
    }

    private static int fade(int argb, float fraction) {
        return (argb & 0xffffff) | (Math.round(fraction * 255) << 24);
    }

    private static ColorStateList states(int on, int off) {
        return new ColorStateList(new int[][] {{-android.R.attr.state_enabled}, {}}, new int[] {off, on});
    }

    private ShapeDrawable symbol(boolean check, int size, int tint) {
        Path path = new Path();
        if (check) {
            // Material's check in the 24-unit viewport of paint/segment.rs.
            path.moveTo(9, 16.17f);
            path.lineTo(4.83f, 12);
            path.lineTo(3.41f, 13.41f);
            path.lineTo(9, 19);
            path.lineTo(21, 7);
            path.lineTo(19.59f, 5.59f);
            path.close();
        } else {
            path.addRect(5, 11, 19, 13, Path.Direction.CW);
            path.addRect(11, 5, 13, 19, Path.Direction.CW);
        }
        ShapeDrawable glyph = new ShapeDrawable(new PathShape(path, 24, 24));
        glyph.setBounds(0, 0, dp(size), dp(size));
        glyph.setTintList(states(tint, fade(ink, .38f)));
        return glyph;
    }

    Button button(String style, String icon, boolean noTitle, int pressed) {
        boolean add = icon.equals("symbol:add");
        if (add && noTitle) return new IconButton(style, pressed);
        boolean filled = style.equals("filled"), tonal = style.equals("tinted"), plain = style.equals("plain");
        int title = filled ? onPrimary : tonal ? onSecondary : plain ? primary : variant;
        GradientDrawable pill = new GradientDrawable();
        pill.setCornerRadius(dp(20));
        pill.setColor(states(filled ? primary : tonal ? secondary : 0,
                filled || tonal ? fade(ink, tonal ? .12f : .1f) : 0));
        if (style.equals("bordered")) pill.setStroke(dp(1), states(outline, fade(outline, .1f)));
        Button button = new Button(context);
        button.setStateListAnimator(null);
        button.setBackgroundTintList(null);
        button.setBackground(new RippleDrawable(ColorStateList.valueOf(fade(title, .1f)), pill, null));
        button.setTextColor(states(title, fade(filled || tonal ? ink : variant, .38f)));
        button.setMinHeight(dp(40));
        button.setMinWidth(dp(58));
        button.setAllCaps(false);
        button.setTextSize(14);
        button.setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
        int start = dp(plain ? 12 : add ? 16 : 24);
        int end = dp(plain ? (add ? 16 : 12) : 24);
        button.setPaddingRelative(start, dp(8), end, dp(8));
        if (add) {
            button.setCompoundDrawablesRelative(symbol(false, 18, title), null, null, null);
            button.setCompoundDrawablePadding(dp(8));
        }
        return button;
    }

    final class IconButton extends Button {
        private final String style;
        private int pressed = -2;

        IconButton(String style, int state) {
            super(context);
            this.style = style;
            setStateListAnimator(null);
            setBackgroundTintList(null);
            setWidth(dp(40));
            setHeight(dp(40));
            setPadding(dp(8), dp(8), dp(8), dp(8));
            update(state);
        }

        void update(int state) {
            if (pressed == state) return;
            pressed = state;
            setSelected(state == 1);
            int bg = 0, fg = state == 1 ? primary : ink;
            GradientDrawable circle = new GradientDrawable();
            circle.setShape(GradientDrawable.OVAL);
            if (style.equals("bordered")) {
                if (state == 1) {
                    // API 35 lacks public inverse surface roles. Use the opposite scheme.
                    bg = role(color.system_surface_dark, color.system_surface_light,
                            0xff322f35, 0xffe6e0e9);
                    fg = role(color.system_on_surface_dark, color.system_on_surface_light,
                            0xfff5eff7, 0xff322f35);
                } else circle.setStroke(dp(1), states(ink, fade(ink, .38f)));
            } else if (style.equals("tinted")) {
                bg = state == 1 ? role(color.system_secondary_light, color.system_secondary_dark,
                        0xff625b71, 0xffccc2dc) : secondary;
                fg = state == 1 ? role(color.system_on_secondary_light, color.system_on_secondary_dark,
                        0xffffffff, 0xff332d41) : onSecondary;
            } else if (style.equals("filled")) {
                bg = state == 0 ? role(color.system_surface_container_light, color.system_surface_container_dark,
                        0xfff3edf7, 0xff211f26) : primary;
                fg = state == 0 ? variant : onPrimary;
            }
            circle.setColor(states(bg, bg == 0 ? 0 : fade(ink, .1f)));
            setBackground(new RippleDrawable(ColorStateList.valueOf(fade(fg, .1f)), circle, null));
            setCompoundDrawablesRelative(symbol(false, 24, fg), null, null, null);
        }

        @Override public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            info.setCheckable(pressed >= 0);
            info.setChecked(pressed == 1);
        }
    }

    final class Radio extends RadioButton {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);

        Radio() {
            super(context);
            setButtonDrawable(null);
            setMinWidth(dp(24));
            setMinHeight(dp(24));
            setPadding(0, 0, 0, 0);
            paint.setStrokeWidth(2 * getResources().getDisplayMetrics().density);
        }

        @Override protected void onDraw(Canvas canvas) {
            float cx = getWidth() / 2f, cy = getHeight() / 2f;
            paint.setColor(!isEnabled() ? fade(ink, .38f) : isChecked() ? primary : variant);
            paint.setStyle(Paint.Style.STROKE);
            canvas.drawCircle(cx, cy, dp(20) / 2f - paint.getStrokeWidth() / 2, paint);
            if (isChecked()) {
                paint.setStyle(Paint.Style.FILL);
                canvas.drawCircle(cx, cy, dp(12) / 2f - paint.getStrokeWidth() / 2, paint);
            }
        }
    }

    final class Segment extends RadioButton {
        Segment() {
            super(context);
            setButtonDrawable(null);
            setBackgroundTintList(null);
            setMinHeight(dp(40));
            setMinWidth(dp(58));
            setAllCaps(false);
            setTextSize(14);
            setGravity(Gravity.CENTER);
            setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
            setCompoundDrawablePadding(dp(8));
            setPadding(dp(12), dp(8), dp(12), dp(8));
        }

        void update() {
            ViewGroup group = (ViewGroup) getParent();
            int index = group.indexOfChild(this);
            boolean rtl = getLayoutDirection() == LAYOUT_DIRECTION_RTL;
            float start = index == 0 ? dp(20) : 0;
            float end = index == group.getChildCount() - 1 ? dp(20) : 0;
            float l = rtl ? end : start, r = rtl ? start : end;
            int fg = isChecked() ? onSecondary : ink;
            GradientDrawable shape = new GradientDrawable();
            shape.setCornerRadii(new float[] {l,l,r,r,r,r,l,l});
            shape.setColor(isChecked() ? secondary : 0);
            shape.setStroke(dp(1), states(edge, fade(ink, .12f)));
            setBackground(new RippleDrawable(ColorStateList.valueOf(fade(fg, .1f)), shape, null));
            setTextColor(states(fg, fade(ink, .38f)));
            setCompoundDrawablesRelative(isChecked() ? symbol(true, 18, fg) : null, null, null, null);
        }
    }

    // Match host/painted/src/paint/material.rs while retaining Android's
    // checkable state, keyboard operation and accessibility semantics.
    final class Mark extends CheckBox {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path tick = new Path();

        Mark() {
            super(context);
            setButtonDrawable(null);
            setMinWidth(dp(24));
            setMinHeight(dp(24));
            setPadding(0, 0, 0, 0);
            paint.setStrokeCap(Paint.Cap.SQUARE);
            paint.setStrokeWidth((int)(2 * getResources().getDisplayMetrics().density));
        }

        @Override protected void onDraw(Canvas canvas) {
            float w = dp(20), r = dp(2);
            float x = Math.round((getWidth() - w) / 2), y = Math.round((getHeight() - w) / 2);
            float inset = isChecked() ? 0 : paint.getStrokeWidth() / 2;
            paint.setColor(!isEnabled() ? fade(ink, .38f) : isChecked() ? primary : variant);
            paint.setStyle(isChecked() ? Paint.Style.FILL : Paint.Style.STROKE);
            canvas.drawRoundRect(x + inset, y + inset, x + w - inset, y + w - inset, r - inset, r - inset, paint);
            if (!isChecked()) return;
            tick.reset();
            tick.moveTo(x + .2f * w, y + .5f * w);
            tick.lineTo(x + .4f * w, y + .7f * w);
            tick.lineTo(x + .8f * w, y + .3f * w);
            paint.setStyle(Paint.Style.STROKE);
            paint.setColor(isEnabled() ? onPrimary : surface);
            canvas.drawPath(tick, paint);
        }
    }

    final class Field extends EditText {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private String label = "";
        boolean edited;

        Field() {
            super(context);
            setSingleLine();
            setMinHeight(dp(56));
            setTextSize(16);
            setTextColor(states(ink, fade(ink, .38f)));
            setHintTextColor(states(variant, fade(ink, .38f)));
            GradientDrawable box = new GradientDrawable();
            int r = dp(4);
            box.setCornerRadii(new float[] {r,r,r,r,0,0,0,0});
            box.setColor(field);
            setBackgroundTintList(null);
            setBackground(box);
            paint.setTextSize(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 12,
                    getResources().getDisplayMetrics()));
        }

        void label(String value) {
            label = value;
            boolean floated = !label.isEmpty() && (isFocused() || length() > 0);
            setHint(floated ? "" : label);
            setPadding(dp(16), dp(floated ? 24 : 8), dp(16), dp(8));
        }

        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            boolean focused = isEnabled() && isFocused();
            paint.setColor(!isEnabled() ? fade(ink, .38f) : focused ? primary : variant);
            int x = getScrollX(), y = getScrollY();
            int bottom = y + getHeight();
            canvas.drawRect(x, bottom - dp(focused ? 2 : 1), x + getWidth(), bottom, paint);
            if (length() > 0 || focused) {
                float baseline = y + dp(16) - (paint.ascent() + paint.descent()) / 2;
                canvas.drawText(label, x + dp(16), baseline, paint);
            }
        }
    }
}
