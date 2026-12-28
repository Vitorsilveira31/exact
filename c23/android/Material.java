package dev.exact.c23;

import android.R.color;
import android.animation.ValueAnimator;
import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.graphics.drawable.ShapeDrawable;
import android.graphics.drawable.shapes.PathShape;
import android.os.Build;
import android.os.SystemClock;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.view.accessibility.AccessibilityNodeInfo;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.ImageButton;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.RadioButton;
import android.widget.TextView;

// The relevant Material rows from kernel/tables/schema.json. The original
// reader maps the same roles in Palette.kt and Legacy.kt.
final class Material {
    private final Context context;
    private final boolean dark;
    final int surface, ink;
    final int variant, outline, field;
    final int primary;
    private final int onPrimary, secondary, onSecondary, edge;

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

    private int sp(int n) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, n,
                context.getResources().getDisplayMetrics()));
    }

    private static int fade(int argb, float fraction) {
        return (argb & 0xffffff) | (Math.round(fraction * 255) << 24);
    }

    private static ColorStateList states(int on, int off) {
        return new ColorStateList(new int[][] {{-android.R.attr.state_enabled}, {}}, new int[] {off, on});
    }

    private ShapeDrawable symbol(boolean check, int pixels, int tint) {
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
        glyph.setBounds(0, 0, pixels, pixels);
        glyph.setTintList(states(tint, fade(ink, .38f)));
        return glyph;
    }

    final class CanvasLabel extends TextView {
        private float pitch;
        boolean allowOverhang, canvasCenter;

        CanvasLabel() { super(context); }

        void setPitch(float value) {
            int target = Math.round(value);
            var fm = getPaint().getFontMetricsInt();
            int advance = fm.descent - fm.ascent;
            // As in Native.layoutAdvancePx, include the font gap only for tight lines.
            int natural = target < advance ? getPaint().getFontMetricsInt(null) : advance;
            setLineSpacing(target - natural, 1);
            if (pitch != value) {
                pitch = value;
                requestLayout();
                invalidate();
            }
        }

        // Native.plainLineWidth measures short ASCII strings as one run.
        // TextView otherwise drops the tracking at the two outer edges.
        private void measureSpacedLine(int widthSpec, float density) {
            CharSequence text = getText();
            int n = text.length();
            if (n == 0 || n > 64 || text instanceof android.text.Spanned || getLineCount() != 1
                    || getLayout().getEllipsisCount(0) != 0 || MeasureSpec.getMode(widthSpec) == MeasureSpec.EXACTLY) return;
            for (int i = 0; i < n; i++) if (text.charAt(i) < ' ' || text.charAt(i) > '~') return;
            float advance = getPaint().getRunAdvance(text, 0, n, 0, n, false, n);
            int width = Math.round((float) Math.ceil(Math.ceil(advance) / density) * density)
                    + getCompoundPaddingLeft() + getCompoundPaddingRight();
            if (getMaxWidth() >= 0) width = Math.min(width, getMaxWidth());
            width = Math.max(width, Math.max(getMinWidth(), getSuggestedMinimumWidth()));
            setMeasuredDimension(resolveSizeAndState(width, widthSpec, 0), getMeasuredHeightAndState());
        }

        // TextView adds leading between lines only. Native.multilineMetrics
        // includes the last line and rounds once in logical pixels.
        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            super.onMeasure(widthSpec, heightSpec);
            float density = getResources().getDisplayMetrics().density;
            if (getLetterSpacing() != 0) measureSpacedLine(widthSpec, density);
            if (pitch <= 0 || getLayout() == null || MeasureSpec.getMode(heightSpec) == MeasureSpec.EXACTLY) return;
            int lines = Math.max(getLineCount(), getMinLines());
            int height = Math.round((float) Math.ceil(lines * pitch / density) * density);
            if (lines > 1 && getLineSpacingExtra() >= 0) height = Math.max(height, getLayout().getHeight());
            height += getCompoundPaddingTop() + getCompoundPaddingBottom();
            height = Math.max(height, Math.max(getSuggestedMinimumHeight(), getMinHeight()));
            setMeasuredDimension(getMeasuredWidthAndState(), resolveSizeAndState(height, heightSpec, 0));
        }

        @Override protected void onDraw(Canvas canvas) {
            var paint = getPaint();
            float shift = pitch <= 0 ? 0 : (pitch - (paint.descent() - paint.ascent())) * .5f;
            // CanvasPrimitives.drawTextFast keeps the fractional baseline.
            // Layout rounds it, changing underline and strike-through coverage.
            if (getLineCount() == 1 && getLayout().getEllipsisCount(0) == 0
                    && (canvasCenter || allowOverhang || paint.isUnderlineText() || paint.isStrikeThruText())
                    && !(getText() instanceof android.text.Spanned)) {
                paint.setColor(getCurrentTextColor());
                float x = getCompoundPaddingLeft() + getLayout().getLineLeft(0);
                if (canvasCenter) {
                    float width = getWidth() - getCompoundPaddingLeft() - getCompoundPaddingRight();
                    x = getScrollX() + getCompoundPaddingLeft() + Math.max(0, width - paint.measureText(getText().toString())) / 2;
                }
                canvas.drawText(getText().toString(), x, getCompoundPaddingTop() + shift - paint.ascent(), paint);
                return;
            }
            if (pitch <= 0 || getLayout() == null) {
                super.onDraw(canvas);
                return;
            }
            if (getLineCount() == 1) shift -= paint.ascent() + getLayout().getLineBaseline(0);
            int save = canvas.save();
            canvas.translate(0, shift);
            super.onDraw(canvas);
            canvas.restoreToCount(save);
        }

        // View truncates alpha to an integer. Draw the layer here to round
        // to the nearest byte like CanvasPrimitives.
        @Override protected boolean onSetAlpha(int alpha) { return true; }

        @Override public void draw(Canvas canvas) {
            int alpha = Math.round(255 * getAlpha());
            int save = alpha < 255 ? canvas.saveLayerAlpha(0, 0, getWidth(), getHeight(), alpha) : -1;
            super.draw(canvas);
            if (save >= 0) canvas.restoreToCount(save);
        }
    }

    // CanvasPrimitives draws the measured text at a fractional center. TextView's
    // Layout rounds its alignment offsets before handing the line to Skia.
    private static void drawCaption(Canvas canvas, TextView text) {
        drawCaption(canvas, text, true);
    }

    private static void drawCaption(Canvas canvas, TextView text, boolean control) {
        var paint = text.getPaint();
        paint.setColor(text.getCurrentTextColor());
        int width = text.getWidth() - text.getPaddingLeft() - text.getPaddingRight();
        int height = text.getHeight() - text.getPaddingTop() - text.getPaddingBottom();
        String label = android.text.TextUtils.ellipsize(text.getText(), paint, width,
                android.text.TextUtils.TruncateAt.END).toString();
        float x = text.getPaddingLeft() + (width - paint.measureText(label)) / 2;
        if ((text.getGravity() & Gravity.RELATIVE_HORIZONTAL_GRAVITY_MASK) == Gravity.START)
            x = text.getPaddingLeft() + (text.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL
                    ? width - paint.measureText(label) : 0);
        float y = text.getPaddingTop() + (height - paint.ascent() - paint.descent()) / 2;
        if (!control) {
            // A pressable centers a measured text child, including the
            // fractional line box left by rounding up to whole dp.
            float density = text.getResources().getDisplayMetrics().density;
            float line = (float)Math.ceil((paint.descent() - paint.ascent()) / density) * density;
            y = text.getPaddingTop() + (height - line) / 2 - paint.ascent();
        }
        canvas.drawText(label, x, y, paint);
    }

    final class Caption extends TextView {
        private final boolean centered;

        Caption(boolean centered) {
            super(context);
            this.centered = centered;
            if (centered) setGravity(Gravity.CENTER);
        }

        @Override protected void onDraw(Canvas canvas) {
            if (getLineCount() == 1 && getGravity() == Gravity.CENTER) drawCaption(canvas, this);
            else if (!centered && getLineCount() == 1 && getLayout() != null) {
                // Preserve Android shaping and alignment. TextView otherwise clips the
                // ends of glyphs at the measured advance, unlike the canvas host.
                int save = canvas.save();
                getPaint().setColor(getCurrentTextColor());
                canvas.translate(getCompoundPaddingLeft(), getBaseline() - getLayout().getLineBaseline(0));
                getLayout().draw(canvas);
                canvas.restoreToCount(save);
            } else super.onDraw(canvas);
        }
    }

    // Match the command targets admitted as native controls by
    // contract/lower/src/controls.rs. Other invokers lay out their text.
    private static boolean nativeCaption(Forma forma, int node) {
        if ("none".equals(forma.prop(node, "appearance")) || forma.has(node, "href")) return false;
        if (!forma.has(node, "commandfor")) return true;
        switch (forma.prop(node, "command")) {
            case "close": case "show-modal": case "show-popover": case "toggle-popover": return true;
            default: return false;
        }
    }

    private static final int[] ACCESSIBILITY_BODY_SIZES = {28, 33, 40, 47, 53};

    private Button caption(int color, boolean control) {
        Button button = new Button(context) {
            @Override protected void onMeasure(int width, int height) {
                if (control && length() > 0 && MeasureSpec.getMode(width) != MeasureSpec.EXACTLY) {
                    // core-layout's title_insets gives a plain control 12 dp on
                    // either side, increasing at accessibility text sizes.
                    int inset = 24;
                    int body = sp(16);
                    for (int step : ACCESSIBILITY_BODY_SIZES) if (body >= dp(step)) inset += 4;
                    int desired = (int)Math.ceil(getPaint().measureText(getText().toString()))
                            + dp(inset) + getPaddingLeft() + getPaddingRight();
                    width = MeasureSpec.makeMeasureSpec(resolveSize(desired, width), MeasureSpec.EXACTLY);
                }
                super.onMeasure(width, height);
            }
            @Override protected void onDraw(Canvas canvas) {
                drawCaption(canvas, this, control);
            }

            @Override protected boolean onSetAlpha(int alpha) {
                return !control || super.onSetAlpha(alpha);
            }

            @Override public void draw(Canvas canvas) {
                int alpha = control ? 255 : Math.round(255 * getAlpha());
                // As in CanvasPrimitives.saveLayer, include the possible
                // overhang of the caption when fading a pressable box.
                int ink = Math.min(getHeight(), dp(32));
                int save = alpha < 255 ? canvas.saveLayerAlpha(-ink, -ink,
                        getWidth() + ink, getHeight() + ink, alpha) : -1;
                super.draw(canvas);
                if (save >= 0) canvas.restoreToCount(save);
            }
        };
        setupCaption(button, color, control);
        return button;
    }

    private void setupCaption(Button button, int color, boolean control) {
        button.setStateListAnimator(null);
        button.setBackgroundTintList(null);
        button.setBackground(new RippleDrawable(ColorStateList.valueOf(fade(color, .1f)), null,
                new android.graphics.drawable.ColorDrawable(color)));
        button.setTextColor(states(color, fade(color, .38f)));
        // kernel/schema/src/metrics.rs gives a plain button a 34 dp height.
        int minimum = control ? dp(34) : 0;
        button.setMinimumHeight(minimum);
        button.setMinHeight(minimum);
        button.setAllCaps(false);
        button.setTextSize(16);
        button.setTypeface(Typeface.create(Typeface.SANS_SERIF, 400, false));
        button.setIncludeFontPadding(false);
        button.setPadding(0, 0, 0, 0);
        button.setLetterSpacing(0);
        button.setGravity(Gravity.CENTER);
    }

    Button button(String style, String icon, boolean noTitle, int pressed, Forma forma, int node) {
        boolean add = icon.equals("symbol:add");
        if (add && noTitle) return new IconButton(style, pressed, forma);
        if (style.isEmpty()) {
            if (forma.simpleColors) return caption(forma.ink, nativeCaption(forma, node));
            style = "bordered";
        }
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
            button.setCompoundDrawablesRelative(symbol(false, dp(18), title), null, null, null);
            button.setCompoundDrawablePadding(dp(8));
        }
        return button;
    }

    final class IconButton extends Button {
        private final String style;
        final boolean canvas;
        private final int foreground;
        private int pressed = -2;

        IconButton(String style, int state, Forma forma) {
            super(context);
            this.style = style;
            // Unstyled canvas symbols occupy a body-size square in the layout.
            canvas = state < 0 && forma.simpleColors && style.isEmpty();
            foreground = canvas ? forma.ink : ink;
            setStateListAnimator(null);
            setBackgroundTintList(null);
            int size = canvas ? sp(16) : dp(40), pad = canvas ? 0 : dp(8);
            if (canvas) {
                setMinimumWidth(0);
                setMinimumHeight(0);
            }
            setWidth(size);
            setHeight(size);
            setPadding(pad, pad, pad, pad);
            update(state);
        }

        void update(int state) {
            if (pressed == state) return;
            pressed = state;
            setSelected(state == 1);
            int bg = 0, fg = state == 1 ? primary : foreground;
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
            setCompoundDrawablesRelative(symbol(false, canvas ? sp(16) : dp(24), fg), null, null, null);
        }

        @Override public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            info.setCheckable(pressed >= 0);
            info.setChecked(pressed == 1);
        }
    }

    // Paths from the Material column of kernel/tables/schema.json, with the
    // original 960-unit viewport. Only the Up glyph mirrors in an RTL layout.
    private static void contour(Path path, int... xy) {
        path.moveTo(xy[0], xy[1]);
        for (int i = 2; i < xy.length; i += 2) path.lineTo(xy[i], xy[i + 1]);
        path.close();
    }

    private static Path navigationGlyph(String source) {
        Path path = new Path();
        path.setFillType(Path.FillType.EVEN_ODD);
        switch (source) {
            case "symbol:back":
                contour(path, 313,-440, 537,-216, 480,-160, 160,-480, 480,-800, 537,-744,
                        313,-520, 800,-520, 800,-440);
                break;
            case "symbol:home":
                contour(path, 240,-200, 360,-200, 360,-440, 600,-440, 600,-200, 720,-200,
                        720,-560, 480,-740, 240,-560);
                contour(path, 160,-120, 160,-600, 480,-840, 800,-600, 800,-120, 520,-120,
                        520,-360, 440,-360, 440,-120);
                break;
            case "symbol:star":
                contour(path, 354,-287, 480,-363, 606,-286, 573,-430, 684,-526, 538,-539,
                        480,-675, 422,-540, 276,-527, 387,-430);
                contour(path, 233,-120, 298,-401, 80,-590, 368,-615, 480,-880, 592,-615,
                        880,-590, 662,-401, 727,-120, 480,-269);
                break;
            case "symbol:settings":
                contour(path, 370,-80, 354,-208, 330,-220, 307,-235, 188,-185, 78,-375,
                        181,-453, 180,-480, 181,-507, 78,-585, 188,-775, 307,-725, 330,-740,
                        354,-752, 370,-880, 590,-880, 606,-752, 630,-740, 653,-725, 772,-775,
                        882,-585, 779,-507, 780,-480, 778,-453, 881,-375, 771,-185, 653,-235,
                        630,-220, 606,-208, 590,-80);
                contour(path, 440,-160, 519,-160, 533,-266, 591,-290, 639,-327, 738,-286,
                        777,-354, 691,-419, 698,-449, 700,-480, 698,-512, 691,-541, 777,-606,
                        738,-674, 639,-632, 591,-671, 533,-694, 520,-800, 441,-800, 427,-694,
                        370,-671, 321,-633, 222,-674, 183,-606, 269,-542, 262,-512, 260,-480,
                        262,-449, 269,-419, 183,-354, 222,-286, 321,-328, 370,-290, 427,-266);
                path.addCircle(482, -480, 140, Path.Direction.CW);
                break;
        }
        path.offset(0, 960);
        return path;
    }

    // host/painted/src/presenter/bars/look.rs, small top app bar. The
    // navigation action is a real button with a 48 dp accessibility target.
    final class TopBar extends LinearLayout {
        private final ImageButton up;

        TopBar(Runnable back) {
            super(context);
            setOrientation(HORIZONTAL);
            setGravity(Gravity.CENTER_VERTICAL);
            setMinimumHeight(Math.max(dp(64), sp(28)));
            setBackgroundColor(surface);
            up = new ImageButton(context);
            var glyph = new ShapeDrawable(new PathShape(navigationGlyph("symbol:back"), 960, 960));
            glyph.setIntrinsicWidth(dp(24));
            glyph.setIntrinsicHeight(dp(24));
            glyph.setTint(ink);
            up.setImageDrawable(glyph);
            up.setPadding(0, 0, 0, 0);
            up.setContentDescription("Back");
            GradientDrawable mask = new GradientDrawable();
            mask.setShape(GradientDrawable.OVAL);
            mask.setColor(ink);
            up.setBackground(new RippleDrawable(ColorStateList.valueOf(fade(ink, .1f)), null, mask));
            up.setOnClickListener(v -> back.run());
            addView(up, dp(48), dp(48));
        }

        void update(boolean canBack) {
            up.setVisibility(canBack ? VISIBLE : GONE);
            setPaddingRelative(dp(canBack ? 4 : 12), 0, dp(4), 0);
        }

        @Override public void onRtlPropertiesChanged(int direction) {
            super.onRtlPropertiesChanged(direction);
            if (up != null) up.setScaleX(direction == LAYOUT_DIRECTION_RTL ? -1 : 1);
        }

        void title(TextView text) {
            text.setTypeface(Typeface.DEFAULT);
            text.setTextSize(22);
            text.setIncludeFontPadding(false);
            text.setSingleLine();
            text.setEllipsize(android.text.TextUtils.TruncateAt.END);
            text.setPaddingRelative(dp(4), 0, dp(4), 0);
        }
    }

    final class NavigationBar extends LinearLayout {
        NavigationBar() {
            super(context);
            setOrientation(HORIZONTAL);
            setMinimumHeight(Math.max(dp(80), dp(40) + sp(16)));
            setBackgroundColor(role(color.system_surface_container_light, color.system_surface_container_dark,
                    0xfff3edf7, 0xff211f26));
        }
    }

    final class Tab extends Button {
        private final Path symbol;
        private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);

        Tab(String icon, Forma forma, boolean navigation) {
            super(context);
            if (!navigation && forma.simpleColors && icon.isEmpty()) {
                symbol = null;
                setupCaption(this, forma.ink, true);
                return;
            }
            boolean duo=Native.duo();
            symbol = duo ? Duo.glyph(icon) : navigationGlyph(icon);
            Matrix scale = new Matrix();
            float size=dp(24)/(duo?24f:960f);
            scale.setScale(size,size);
            symbol.transform(scale);
            setStateListAnimator(null);
            setBackgroundTintList(null);
            setBackground(new RippleDrawable(ColorStateList.valueOf(fade(variant, .1f)), null, null));
            setMinWidth(0);
            setMinimumWidth(0);
            setMinHeight(0);
            setMinimumHeight(0);
            setGravity(Gravity.CENTER);
            setAllCaps(false);
            setSingleLine();
            setEllipsize(android.text.TextUtils.TruncateAt.END);
            setTypeface(Typeface.create("sans-serif-medium", Typeface.NORMAL));
            setIncludeFontPadding(false);
            setTextSize(12);
            setLetterSpacing(.5f / 12);
            setPadding(0, symbol.isEmpty() ? 0 : dp(32), 0, 0);
            int selectedText = role(color.system_secondary_light, color.system_secondary_dark,
                    0xff625b71, 0xffccc2dc);
            setTextColor(new ColorStateList(new int[][] {
                    {-android.R.attr.state_enabled}, {android.R.attr.state_selected}, {}},
                    new int[] {fade(variant, .38f), selectedText, variant}));
        }

        @Override protected void onDraw(Canvas canvas) {
            if (symbol == null) {
                if (isSelected()) {
                    fill.setColor(primary);
                    canvas.drawRect(0, getHeight() - dp(3), getWidth(), getHeight(), fill);
                }
                drawCaption(canvas, this);
                return;
            }
            float x = getWidth() / 2f;
            float y = symbol.isEmpty() ? getHeight() / 2f : (getHeight() - sp(16)) / 2f - dp(4);
            if (isSelected()) {
                fill.setColor(secondary);
                float half = symbol.isEmpty() ? getPaint().measureText(getText().toString()) / 2 + dp(12) : dp(28);
                canvas.drawRoundRect(x - half, y - dp(16), x + half, y + dp(16), dp(16), dp(16), fill);
            }
            fill.setColor(!isEnabled() ? fade(variant, .38f) : isSelected() ? onSecondary : variant);
            canvas.save();
            canvas.translate(x - dp(24) / 2f, y - dp(24) / 2f);
            canvas.drawPath(symbol, fill);
            canvas.restore();
            super.onDraw(canvas);
        }

        @Override public CharSequence getAccessibilityClassName() {
            return "android.app.ActionBar$Tab";
        }
    }

    // Progress.kt paints the indicator across the full control. Keep Android's
    // ProgressBar state and accessibility events, with one animation clock.
    final class Progress extends ProgressBar {
        private static final int AX_MAX = 1_000_000;
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Rect visible = new Rect();
        private int accent;

        Progress(boolean ring) {
            super(context, null, android.R.attr.progressBarStyleHorizontal);
            setIndeterminateDrawable(null);
            setProgressDrawable(null);
            setIndeterminate(ring);
        }

        void update(int node, Forma forma) {
            int color = forma.color(node, "AccentColor");
            if (accent != color || getProgressTintList() == null) {
                accent = color;
                var tint = ColorStateList.valueOf(color);
                setProgressTintList(tint);
                setIndeterminateTintList(tint);
                invalidate();
            }
            if (isIndeterminate()) return;
            int direction = LAYOUT_DIRECTION_INHERIT;
            for (int i = node; i >= 0; i = Native.parent(i)) {
                String value = forma.prop(i, "direction");
                if ("rtl".equals(value)) { direction = LAYOUT_DIRECTION_RTL; break; }
                if ("ltr".equals(value)) { direction = LAYOUT_DIRECTION_LTR; break; }
            }
            setLayoutDirection(direction);
            float max = Forma.number(forma.prop(node, "max"));
            if (max <= 0) max = 1;
            float value = Math.max(0, Math.min(max, Forma.number(forma.prop(node, "value"))));
            // Preserve integral authored units. The scene encodes fractional
            // values in millionths, including the default maximum of one.
            if (max > 1 && max == (int)max && value == (int)value) {
                setMax((int)max);
                setProgress((int)value);
            } else {
                setMax(AX_MAX);
                setProgress(Math.round(value / max * AX_MAX));
            }
        }

        private int sceneValue() {
            return Math.round((float)getProgress() / Math.max(1, getMax()) * AX_MAX);
        }

        @Override public void onInitializeAccessibilityNodeInfo(AccessibilityNodeInfo info) {
            super.onInitializeAccessibilityNodeInfo(info);
            if (!isIndeterminate()) info.setRangeInfo(new AccessibilityNodeInfo.RangeInfo(
                    AccessibilityNodeInfo.RangeInfo.RANGE_TYPE_PERCENT, 0, 100, sceneValue() / 10_000f));
        }

        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            int size = isIndeterminate() ? dp(20) : sp(16);
            int width = isIndeterminate() ? size : 10 * size;
            setMeasuredDimension(resolveSizeAndState(Math.max(width, getSuggestedMinimumWidth()), widthSpec, 0),
                    resolveSizeAndState(Math.max(size, getSuggestedMinimumHeight()), heightSpec, 0));
        }

        @Override protected void onDraw(Canvas canvas) {
            float w = getWidth(), h = getHeight();
            if (w <= 0 || h <= 0) return;
            float density = getResources().getDisplayMetrics().density;
            if (isIndeterminate()) {
                float diameter = Math.min(Math.min(w, h), 40f * density);
                float stroke = diameter / 10f, r = (diameter - stroke) / 2f;
                boolean spin = ValueAnimator.areAnimatorsEnabled();
                long time = spin ? SystemClock.uptimeMillis() : 0;
                paint.setColor(accent);
                paint.setStyle(Paint.Style.STROKE);
                paint.setStrokeWidth(stroke);
                paint.setStrokeCap(Paint.Cap.ROUND);
                canvas.drawArc(w / 2 - r, h / 2 - r, w / 2 + r, h / 2 + r,
                        time % 1200 * .3f - 90, 280, false, paint);
                float left = (w - diameter) / 2, top = (h - diameter) / 2;
                if (spin && isShown() && getWindowVisibility() == VISIBLE && getAlpha() > 0
                        && getLocalVisibleRect(visible) && visible.left < left + diameter && visible.right > left
                        && visible.top < top + diameter && visible.bottom > top) postInvalidateOnAnimation();
                return;
            }
            float r = Math.min(h / 2, 2f * density);
            float top = h / 2 - r, bottom = h / 2 + r;
            float length = w * ((float)sceneValue() / AX_MAX);
            boolean rtl = getLayoutDirection() == LAYOUT_DIRECTION_RTL;
            paint.setStyle(Paint.Style.FILL);
            if (length < w) {
                paint.setColor((accent & 0xffffff) | (((accent >>> 24) / 5) << 24));
                canvas.drawRoundRect(0, top, w, bottom, r, r, paint);
            }
            if (length > 0) {
                paint.setColor(accent);
                canvas.drawRoundRect(rtl ? w - length : 0, top, rtl ? w : length, bottom, r, r, paint);
            }
        }
    }

    // Material textStyles in kernel/tables/schema.json. Keep the line box
    // even for single-line labels, which Android's line spacing can skip.
    void style(TextView text, String font, String color) {
        if ("-exact-secondary-label".equals(color)) text.setTextColor(variant);
        if ("-exact-large-title".equals(font) || "-exact-footnote".equals(font)) {
            boolean large = font.equals("-exact-large-title");
            int height = sp(large ? 44 : 16);
            text.setTextSize(large ? 36 : 12);
            text.setTypeface(Typeface.DEFAULT);
            text.setIncludeFontPadding(false);
            text.setLineHeight(height);
            text.setMinHeight(height);
            text.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
        }
    }

    void listRow(View view) {
        view.setMinimumHeight(dp(56));
        view.setPaddingRelative(dp(16), 0, dp(16), 0);
        if (view instanceof TextView) ((TextView) view).setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
    }

    // Preserve fractional group opacity, including overlaps between children.
    // ViewGroup normally truncates the layer opacity instead of rounding it.
    class Layer extends LinearLayout {
        Layer() {
            super(context);
            setWillNotDraw(false);
        }

        @Override protected boolean onSetAlpha(int alpha) { return true; }

        @Override public void draw(Canvas canvas) {
            int alpha = Math.round(255 * getAlpha());
            int save = alpha < 255 ? canvas.saveLayerAlpha(0, 0, getWidth(), getHeight(), alpha) : -1;
            super.draw(canvas);
            if (save >= 0) canvas.restoreToCount(save);
        }
    }

    // A row's children supply its visible and accessible title. Keep them
    // inside a single clickable target and retain each authored text style.
    // LinearLayout truncates every share to whole pixels. A row of
    // percentage-sized captions still needs the exact center of each share.
    final class Row extends Layer {
        Row(boolean opacity) {
            setWillNotDraw(!opacity);
        }

        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            super.onLayout(changed, l, t, r, b);
            if (getOrientation() != HORIZONTAL) return;
            if ((getGravity() & Gravity.VERTICAL_GRAVITY_MASK) == Gravity.CENTER_VERTICAL
                    && getBackground() instanceof Forma.Surface) {
                Paint divider = ((Forma.Surface)getBackground()).divider;
                if (divider != null) {
                    setClipChildren(false);
                    setClipToPadding(false);
                    // The bottom border reduces the content box. Keep fractional centers.
                    float span = getHeight() - getPaddingTop() - getPaddingBottom() - divider.getStrokeWidth();
                    for (int i = 0; i < getChildCount(); i++) {
                        View child = getChildAt(i);
                        child.setY(getPaddingTop() + (span - child.getHeight()) / 2);
                    }
                }
            }
            if (getWeightSum() != 100) return;
            float width = getWidth() - getPaddingLeft() - getPaddingRight();
            for (int i = 0; i < getChildCount(); i++) {
                View child = getChildAt(i);
                if (child.getVisibility() == GONE) continue;
                LayoutParams lp = (LayoutParams)child.getLayoutParams();
                if (lp.weight <= 0 || lp.width != 0 || lp.leftMargin != 0 || lp.rightMargin != 0) return;
            }
            boolean rtl = getLayoutDirection() == LAYOUT_DIRECTION_RTL;
            float x = rtl ? getWidth() - getPaddingRight() : getPaddingLeft();
            for (int i = 0; i < getChildCount(); i++) {
                View v = getChildAt(i);
                if (v.getVisibility() == GONE) continue;
                float size = width * ((LayoutParams)v.getLayoutParams()).weight / 100;
                float step = rtl ? -size : size;
                v.setX(x + (step - v.getWidth()) / 2);
                x += step;
            }
        }
    }

    final class RichButton extends LinearLayout {
        TextView inline;
        RichButton() {
            super(context);
            setOrientation(HORIZONTAL);
            setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            setFocusable(true);
            setScreenReaderFocusable(true);
            setMinimumHeight(dp(48));
            setBackground(new RippleDrawable(ColorStateList.valueOf(fade(ink, .1f)), null,
                    new android.graphics.drawable.ColorDrawable(ink)));
        }

        void inline(String id) {
            inline = new TextView(context);
            inline.setTag(id);
            inline.setTextSize(16);
            addView(inline, LayoutParams.WRAP_CONTENT, LayoutParams.WRAP_CONTENT);
        }

        void update(int i, boolean visible) {
            if (inline == null) return;
            inline.setTag(visible ? Native.decode(Native.labelId(i)) : null);
            if (visible) inline.setText(Native.decode(Native.text(i)));
        }

        @Override public CharSequence getAccessibilityClassName() {
            return Button.class.getName();
        }
    }

    final class Radio extends RadioButton {
        int accent = primary;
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
            paint.setColor(!isEnabled() ? fade(ink, .38f) : isChecked() ? accent : variant);
            paint.setStyle(Paint.Style.STROKE);
            canvas.drawCircle(cx, cy, dp(20) / 2f - paint.getStrokeWidth() / 2, paint);
            if (isChecked()) {
                paint.setStyle(Paint.Style.FILL);
                canvas.drawCircle(cx, cy, dp(12) / 2f - paint.getStrokeWidth() / 2, paint);
            }
        }
    }

    final class Segment extends RadioButton {
        private final Paint fill;

        Segment(Forma forma) {
            super(context);
            setButtonDrawable(null);
            if (forma.simpleColors) {
                fill = new Paint(Paint.ANTI_ALIAS_FLAG);
                fill.setColor(secondary);
                setupCaption(this, forma.ink, true);
                return;
            }
            fill = null;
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

        @Override protected void onDraw(Canvas canvas) {
            if (fill == null) {
                super.onDraw(canvas);
                return;
            }
            if (isChecked()) {
                float r = Math.min(getWidth(), getHeight()) / 2f;
                canvas.drawRoundRect(0, 0, getWidth(), getHeight(), r, r, fill);
            }
            drawCaption(canvas, this);
        }

        void update() {
            if (fill != null) return;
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
            setCompoundDrawablesRelative(isChecked() ? symbol(true, dp(18), fg) : null, null, null, null);
        }
    }

    // Match host/painted/src/paint/material.rs while retaining Android's
    // checkable state, keyboard operation and accessibility semantics.
    final class Mark extends CheckBox {
        int accent = primary;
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
            paint.setColor(!isEnabled() ? fade(ink, .38f) : isChecked() ? accent : variant);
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
        final boolean plain;
        final boolean canvasField;
        private boolean collapseInsets;
        private int baselineShift;
        final ColorStateList defaultHints;
        boolean edited;

        Field(boolean bare, boolean canvasField, boolean fixedPalette) {
            super(context);
            this.canvasField = canvasField;
            this.plain = bare || canvasField;
            setSingleLine();
            setMinHeight(plain ? 0 : dp(56));
            setTextSize(16);
            if (canvasField) {
                // Match ExactFieldHost for plans without Material color roles.
                setGravity(Gravity.CENTER_VERTICAL | Gravity.START);
                setLetterSpacing(0);
                setTextColor(fixedPalette ? dark ? 0xfff8fafc : 0xff0f172a : ink);
                setHintTextColor(fixedPalette ? dark ? 0xff94a3b8 : 0xff64748b : variant);
            } else {
                setTextColor(states(ink, fade(ink, .38f)));
                setHintTextColor(states(variant, fade(ink, .38f)));
            }
            defaultHints = getHintTextColors();
            setBackgroundTintList(null);
            if (plain) {
                setBackground(null);
                if (!bare) setBackgroundColor(fixedPalette ? dark ? 0xff1e293b : 0xfff1f5f9 : field);
                setPadding(0, 0, 0, 0);
                return;
            }
            GradientDrawable box = new GradientDrawable();
            int r = dp(4);
            box.setCornerRadii(new float[] {r,r,r,r,0,0,0,0});
            box.setColor(field);
            setBackground(box);
            paint.setTextSize(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 12,
                    getResources().getDisplayMetrics()));
        }

        @Override protected void onMeasure(int width, int height) {
            if (canvasField && MeasureSpec.getMode(width) != MeasureSpec.EXACTLY) {
                // engine/core/src/layout_seam.rs FIELD_SAMPLES. The width of
                // an unstyled input is independent of the current draft.
                int sample = (int)Math.ceil(getPaint().measureText("00000000000000000000"));
                int desired = sample + getPaddingLeft() + getPaddingRight();
                width = MeasureSpec.makeMeasureSpec(resolveSize(desired, width), MeasureSpec.EXACTLY);
            }
            // The single-line overlay gets its line advance from the canvas.
            if (canvasField && MeasureSpec.getMode(height) != MeasureSpec.EXACTLY) {
                int line = getLineHeight() + getPaddingTop() + getPaddingBottom();
                int size = resolveSize(Math.max(getMinimumHeight(), line), height);
                height = MeasureSpec.makeMeasureSpec(size, MeasureSpec.EXACTLY);
            }
            Paint.FontMetricsInt metrics = null;
            if (canvasField) {
                // InputEditText.kt keeps the line centered if its insets
                // would otherwise leave too little room for the glyphs.
                int padding = getPaddingTop() + getPaddingBottom();
                if (padding != 0) metrics = getPaint().getFontMetricsInt();
                collapseInsets = metrics != null && MeasureSpec.getSize(height) - padding < metrics.descent - metrics.ascent;
                setIncludeFontPadding(metrics == null || collapseInsets);
                baselineShift = 0;
            }
            super.onMeasure(width, height);
            if (metrics != null && !collapseInsets)
                baselineShift = Math.min(getPaddingBottom(), Math.max(0, -metrics.top - getBaseline()));
        }

        @Override public int getCompoundPaddingTop() {
            return collapseInsets ? 0 : super.getCompoundPaddingTop() + baselineShift;
        }
        @Override public int getCompoundPaddingBottom() {
            return collapseInsets ? 0 : super.getCompoundPaddingBottom() - baselineShift;
        }
        @Override public void scrollTo(int x, int y) {
            // Keep unfocused single-line text and its hint at the same
            // origin when a network response replaces the empty value.
            super.scrollTo(x, canvasField && !isFocused() ? 0 : y);
        }

        void label(String value) {
            if (plain) {
                if (!value.equals(label)) setHint(value);
                label = value;
                return;
            }
            label = value;
            boolean floated = !label.isEmpty() && (isFocused() || length() > 0);
            setHint(floated ? "" : label);
            setPadding(dp(16), dp(floated ? 24 : 8), dp(16), dp(8));
        }

        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            if (plain) return;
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
