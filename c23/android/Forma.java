package dev.exact.c23;

import android.animation.ValueAnimator;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Rect;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.util.DisplayMetrics;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.Locale;
import java.util.WeakHashMap;

import static dev.exact.c23.Native.decode;

// C chooses the value at each node, including inherited mode and scheme
// pins. Keep the inherited colour's *name* until it reaches the text.
final class Forma {
    private final Context context;
    private final int night;
    private final Material[] palettes = new Material[2];
    private final DisplayMetrics metrics;
    private final HashMap<String, Integer> tokens = new HashMap<>();
    private final ArrayList<HashMap<String, Integer>> styles = new ArrayList<>();
    private final String[] foreground;
    private static final byte LOGICAL_PADDING = 1, LOGICAL_MARGIN = 2, LOGICAL_INSET = 4;
    private final byte[] logical;
    private final WeakHashMap<View, Rect> paddingDefaults = new WeakHashMap<>();
    private final float rem;
    private final Charts charts = new Charts();
    final boolean simpleColors, fixedPalette;
    final int surface, ink;

    Forma(Context context, Material material, boolean dark) {
        this.context = context;
        night = dark ? 1 : 0;
        palettes[night] = material;
        metrics = context.getResources().getDisplayMetrics();
        int count = Native.tokenCount();
        for (int j = 0; j < count; j++) tokens.put(decode(Native.tokenName(j)), j);
        foreground = new String[Native.count()];
        logical = new byte[foreground.length];
        rem = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 16, metrics) / metrics.density;
        // The Files plan has computed row colors. The Android linker
        // selects the device palette for its field even before the first reply.
        boolean controlPalette = Native.files();
        for (int i = 0; i < foreground.length; i++) {
            int n = Native.styleCount(i);
            HashMap<String, Integer> names = n > 0 ? new HashMap<>() : null;
            for (int j = 0; j < n; j++) {
                String key = decode(Native.styleKey(i, j));
                names.put(key, j);
                switch (key) {
                    case "padding-inline": case "padding-inline-start": case "padding-inline-end": case "padding-block":
                        logical[i] |= LOGICAL_PADDING;
                        break;
                    case "margin-inline": case "margin-inline-start": case "margin-inline-end": case "margin-block":
                        logical[i] |= LOGICAL_MARGIN;
                        break;
                    case "inset-inline-start": case "inset-inline-end":
                        if (Native.absolute(i) != 0) logical[i] |= LOGICAL_INSET;
                        break;
                }
            }
            styles.add(names);
            if (!controlPalette) {
                String tag = decode(Native.tag(i));
                controlPalette = "progress".equals(tag) || "link".equals(tag) && linkUsesPalette(i)
                        || has(i, "border") && borderUsesPalette(i)
                        || "image".equals(tag) && (has(i, "-exact-tint-color")
                            || !decode(Native.icon(i)).isEmpty() && !decode(Native.color(i)).isEmpty())
                        || "list".equals(tag) && "inset-grouped".equals(prop(i, "listStyle"));
            }
        }
        simpleColors = Native.modern() && !hasRoles();
        // plan_uses_android_palette also enables the platform palette for
        // progress controls, image tints, LinkText and implicit grouped list roles.
        // These preserve the canvas layout and typography.
        fixedPalette = simpleColors && !controlPalette;
        surface = fixedPalette ? dark ? 0xff0f172a : 0xfff8fafc : material.surface;
        ink = fixedPalette ? dark ? 0xfff8fafc : 0xff0f172a : material.ink;
    }

    // The linker sees the color in a shorthand border even before its
    // conditional branch is visible. The role selects the whole window palette.
    private boolean borderUsesPalette(int node) {
        String[] parts = prop(node, "border").trim().split("\\s+", 3);
        return parts.length == 3 && role(parts[2]);
    }

    // contract/lower/src/tags.rs assigns LinkText to text links without
    // their own ink. A link around a layout container keeps its parent ink.
    private boolean linkUsesPalette(int node) {
        if (!decode(Native.color(node)).isEmpty() || !decode(Native.role(node)).isEmpty()
                || has(node, "href") && prop(node, "href").isEmpty()) return false;
        boolean words = false;
        for (int i = node + 1; i < foreground.length; i++) {
            int parent = Native.parent(i);
            if (parent < node) break;
            if (parent != node) continue;
            if (Native.kind(i) != Native.TEXT) {
                String tag = decode(Native.tag(i));
                if (!"image".equals(tag) && !"strong".equals(tag) && !"em".equals(tag)) return false;
            }
            words = true;
        }
        return words;
    }

    private boolean hasRoles() {
        // A named constant such as a fixed hexadecimal ink is not a
        // request for Android's dynamic surface and control palette.
        for (int token : tokens.values()) {
            // An inherited Forma dial leaves the platform defaults intact.
            if (Native.inheritedDial(0, token, 0) && Native.inheritedDial(0, token, 1)) continue;
            String day = decode(Native.tokenValue(0, token, 0));
            if (!literalInk(day) || !literalInk(decode(Native.tokenValue(0, token, 1)))) return true;
        }
        for (int i = 0; i < foreground.length; i++) {
            if (has(i, "accent-color") || role(decode(Native.color(i)))) return true;
            if (styles.get(i) != null) for (String key : styles.get(i).keySet())
                if (key.endsWith("color") && role(prop(i, key))) return true;
        }
        return false;
    }

    private boolean inherited(int node, String name) {
        Integer token = tokens.get(name);
        return token != null && Native.inheritedDial(node, token, night);
    }

    private static boolean literalInk(String value) {
        return value.startsWith("#") || value.matches("light-dark[(] *#[0-9a-fA-F]+ *, *#[0-9a-fA-F]+ *[)]");
    }

    private static boolean role(String value) {
        return value.contains("-exact-") || !value.isEmpty() && Character.isUpperCase(value.charAt(0));
    }

    String prop(int node, String key) {
        var names = styles.get(node);
        Integer i = names == null ? null : names.get(key);
        return i == null ? "" : decode(Native.styleValue(node, i));
    }

    boolean has(int node, String key) {
        var names = styles.get(node);
        return names != null && names.containsKey(key);
    }

    private String resolve(int node, String name) {
        // Aliases can point at another dial. Bound the walk on cyclic input.
        for (int left = tokens.size(); left > 0; left--) {
            Integer index = tokens.get(name);
            if (index == null) break;
            name = decode(Native.tokenValue(node, index, night));
        }
        return name;
    }

    int foregroundColor(int node) {
        String name = foreground[node];
        return name == null || name.isEmpty() ? ink : color(node, name);
    }

    String svgInk(int node) {
        int argb = foregroundColor(node);
        return String.format(java.util.Locale.ROOT, "#%08x", argb << 8 | argb >>> 24);
    }

    String svgPaint(int node, String value) {
        if (!tokens.containsKey(value) && !value.startsWith("light-dark(")) return value;
        int argb = color(node, value);
        return String.format(java.util.Locale.ROOT, "#%08x", argb << 8 | argb >>> 24);
    }

    static float number(String raw) {
        raw = raw.trim();
        if (raw.endsWith("px")) raw = raw.substring(0, raw.length() - 2);
        if (raw.isEmpty()) return 0;
        try {
            float value = Float.parseFloat(raw);
            return Float.isFinite(value) ? value : 0;
        } catch (NumberFormatException ignored) {
            return 0;
        }
    }

    // TapEvent starts at the padding edge, inside the painted border.
    // View.getPadding* includes the content inset, which is not subtracted.
    float paddingEdge(int node, String side) {
        String mode = prop(node, "border-" + side + "-style");
        if (mode.isEmpty()) mode = prop(node, "border-style");
        if ("none".equals(mode) || "hidden".equals(mode)) return 0;
        String width = prop(node, "border-" + side + "-width");
        if (width.isEmpty()) width = prop(node, "border-width");
        if (width.isEmpty()) {
            String[] border = prop(node, "border").trim().split("\\s+", 3);
            if (border.length < 2 || "none".equals(border[1]) || "hidden".equals(border[1])) return 0;
            width = border[0];
        }
        return px(resolve(node, width));
    }

    private float px(String length) {
        if (length.endsWith("rem")) {
            float rem = TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_SP, 16, metrics);
            return number(length.substring(0, length.length() - 3)) * rem;
        }
        if (length.endsWith("em") && Native.caltrain())
            return number(length.substring(0,length.length()-2))*Native.fontSize(0)*metrics.density;
        return number(length) * metrics.density;
    }

    // Oklab's coordinates scale with the cube root of linear RGB. Mixing
    // an opaque colour with black scales each linear channel by weight^3.
    private static int shade(int channel, float weight) {
        double s = channel / 255.0;
        double linear = s <= .04045 ? s / 12.92 : Math.pow((s + .055) / 1.055, 2.4);
        linear *= weight * weight * weight;
        double out = linear <= .0031308 ? 12.92 * linear : 1.055 * Math.pow(linear, 1 / 2.4) - .055;
        return (int) Math.round(out * 255);
    }

    int color(int node, String name) {
        if (name.equalsIgnoreCase("currentcolor")) name = foreground[node];
        if (name == null || name.equals("none")) return Color.TRANSPARENT;
        String value = resolve(node, name);
        if (value.equals("AccentColor")) {
            for (int p = node; p >= 0; p = Native.parent(p)) {
                String accent = prop(p, "accent-color");
                if (!accent.isEmpty() && !"auto".equals(accent)) {
                    value = accent;
                    break;
                }
            }
        }
        if (value.startsWith("light-dark(") && value.endsWith(")")) {
            String[] pair = value.substring(11, value.length() - 1).split(",");
            if (pair.length == 2) value = pair[Native.dark(node, night)].trim();
        }
        if (value.startsWith("color-mix(") && value.endsWith(")")) {
            String[] parts = value.substring(10, value.length() - 1).split(",");
            if (parts.length != 3) return Color.TRANSPARENT;
            String[] source = parts[1].trim().split("\\s+");
            if (source.length != 2 || !source[1].endsWith("%")) return Color.TRANSPARENT;
            float weight = Math.max(0, Math.min(1, number(source[1].substring(0, source[1].length() - 1)) / 100));
            int base = solid(node, resolve(node, source[0]));
            if (parts[2].trim().equals("transparent"))
                return (base & 0xffffff) | (Math.round(Color.alpha(base) * weight) << 24);
            if (parts[0].trim().equals("in oklab") && parts[2].trim().equals("black"))
                return Color.rgb(shade(Color.red(base), weight), shade(Color.green(base), weight),
                        shade(Color.blue(base), weight));
            return Color.TRANSPARENT;
        }
        return solid(node, value);
    }

    private int solid(int node, String value) {
        if (value.startsWith("-exact-") || !value.isEmpty() && Character.isUpperCase(value.charAt(0))) {
            int dark = Native.dark(node, night);
            if (palettes[dark] == null) palettes[dark] = new Material(context, dark != 0);
            Material palette = palettes[dark];
            switch (value) {
                case "AccentColor": case "LinkText": return palette.primary;
                case "GrayText": case "-exact-placeholder": return palette.variant;
                case "-exact-tertiary-label": return (palette.ink & 0xffffff) | 0x99000000;
                case "-exact-quaternary-label": return (palette.ink & 0xffffff) | 0x61000000;
                case "ButtonText": return palette.ink;
                case "ButtonFace": case "-exact-secondary-background":
                case "-exact-secondary-grouped-background": return palette.field;
                case "-exact-grouped-background": return palette.surface;
                case "-exact-tertiary-background": case "-exact-tertiary-grouped-background":
                    return Color.rgb((Color.red(palette.surface) + Color.red(palette.field)) / 2,
                            (Color.green(palette.surface) + Color.green(palette.field)) / 2,
                            (Color.blue(palette.surface) + Color.blue(palette.field)) / 2);
                case "Highlight": return palette.primary;
                case "HighlightText": return Color.luminance(palette.primary) > .179f ? Color.BLACK : Color.WHITE;
                case "AccentColorText": return Color.luminance(color(node, "AccentColor")) > .179f
                        ? Color.BLACK : Color.WHITE;
                case "-exact-system-blue": return dark == 1 ? 0xffa8c8ff : 0xff005ac1;
                case "-exact-system-green": return dark == 1 ? 0xff7fdb82 : 0xff006e1c;
                case "-exact-system-teal": return dark == 1 ? 0xff68d9cd : 0xff006b60;
                case "-exact-secondary-fill": return (palette.ink & 0xffffff) | 0x29000000;
                case "-exact-tertiary-fill": return (palette.ink & 0xffffff) | 0x1f000000;
                case "-exact-system-gray": return dark == 1 ? 0xffb8b9bf : 0xff61646c;
                case "-exact-system-pink": return dark == 1 ? 0xffffb1c2 : 0xffac2856;
                case "-exact-system-orange": return dark == 1 ? 0xffffb783 : 0xff914c00;
                case "-exact-system-yellow": return dark == 1 ? 0xffe8c344 : 0xff725c00;
                case "-exact-system-indigo": return dark == 1 ? 0xffbfbeff : 0xff4845a1;
                case "CanvasText": case "FieldText":
                case "-exact-label": return palette.ink;
                case "-exact-secondary-label": return palette.variant;
                case "Canvas": case "-exact-background": return palette.surface;
                case "Field":
                case "-exact-fill": return palette.field;
                case "-exact-separator": return palette.outline;
                case "-exact-system-red": return dark == 1 ? 0xffffb4ab : 0xffba1a1a;
            }
        }
        if (value.isEmpty()) return Color.TRANSPARENT;
        if (value.startsWith("rgb(") && value.endsWith(")")) {
            String[] components=value.substring(4,value.length()-1).trim().split("[ /]+");
            if (components.length==3 || components.length==4) {
                int[] bytes=new int[4];
                for (int j=0;j<3;j++) bytes[j]=Math.max(0,Math.min(255,Math.round(number(components[j]))));
                bytes[3]=components.length==3?255:Math.max(0,Math.min(255,Math.round(255*number(components[3]))));
                return Color.argb(bytes[3],bytes[0],bytes[1],bytes[2]);
            }
        }
        if (value.startsWith("#") && value.length() == 9)
            value = "#" + value.substring(7) + value.substring(1, 7);
        try {
            return Color.parseColor(value);
        } catch (IllegalArgumentException ignored) {
            return Color.TRANSPARENT;
        }
    }

    View element(int node) {
        if (prop(node, "hatch").equals("swatch")) return new Swatch(context, node);
        switch (decode(Native.tag(node))) {
            case "svg": return new Charts.Svg(context, prop(node, "overflow").equals("visible"));
            case "circle": return new Charts.Circle(context);
            case "polyline": return new Charts.Polyline(context);
            case "list":
                if (prop(node, "virtualized").equals("true"))
                    return new Charts.Rows(context, Math.round(px(prop(node, "estimated-item-height"))));
                break;
        }
        return null;
    }

    // The runtime resolves class order, current values and inherited direction
    // in logical points. Round only once, after conversion to display pixels.
    private int edge(int node, int side, int fallback) {
        float value = Native.boxEdge(node, side, rem, Float.NaN);
        return Float.isFinite(value) ? Math.round(value * metrics.density) : fallback;
    }

    private void logicalPadding(int node, View view) {
        // When a lone inline-start switches sides, restore the other side's
        // original widget inset instead of retaining the previous frame.
        Rect base = paddingDefaults.get(view);
        if (base == null) {
            base = new Rect(view.getPaddingLeft(), view.getPaddingTop(),
                    view.getPaddingRight(), view.getPaddingBottom());
            paddingDefaults.put(view, base);
        }
        view.setPadding(edge(node, 0, base.left), edge(node, 2, base.top),
                edge(node, 1, base.right), edge(node, 3, base.bottom));
    }

    boolean hasInlineOffset(int node) {
        return (logical[node] & LOGICAL_INSET) != 0;
    }

    void watchInlineOffset(int node, View child) {
        View parent = (View)child.getParent();
        // Percentages use the containing block, which can resize without a
        // viewport change. FrameLayout also resets child positions on layout.
        parent.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> placeInlineOffset(node, child));
    }

    void placeInlineOffset(int node, View child) {
        if (child.getVisibility() == View.GONE || !(child.getParent() instanceof View)) return;
        int span = ((View)child.getParent()).getWidth();
        if (span <= 0) return;
        float width = span / metrics.density;
        float left = Native.inlineOffset(node, 0, width, rem, Float.NaN);
        int x;
        if (Float.isFinite(left)) x = Math.round(left * metrics.density);
        else {
            float right = Native.inlineOffset(node, 1, width, rem, Float.NaN);
            x = Float.isFinite(right) ? span - child.getWidth() - Math.round(right * metrics.density) : 0;
        }
        // Move the actual bounds. Translation remains available for animations.
        if (x != child.getLeft()) child.offsetLeftAndRight(x - child.getLeft());
    }

    boolean hasLogicalMargins(int node) {
        return (logical[node] & LOGICAL_MARGIN) != 0;
    }

    void logicalMargins(int node, View view, int gapX, int gapY) {
        var lp = (ViewGroup.MarginLayoutParams)view.getLayoutParams();
        int left = edge(node, 4, 0), right = edge(node, 5, 0);
        int top = edge(node, 6, Math.round(Native.marginTop(node) * metrics.density)) + gapY;
        int bottom = edge(node, 7, 0);
        // The sibling gap follows the parent row, independently of the
        // child's authored writing direction. Never accumulate it on refresh.
        if (view.getLayoutDirection() == View.LAYOUT_DIRECTION_RTL) right += gapX;
        else left += gapX;
        if (lp.leftMargin == left && lp.rightMargin == right && lp.topMargin == top && lp.bottomMargin == bottom)
            return;
        lp.setMargins(left, top, right, bottom);
        view.setLayoutParams(lp);
    }

    void apply(int node, View view) {
        int parent = Native.parent(node);
        String name = decode(Native.color(node));
        if (name.isEmpty() && parent >= 0) name = foreground[parent];
        foreground[node] = name;
        if (view instanceof TextView && name != null && !name.isEmpty() && (Native.kind(node) == Native.TEXT ||
                view instanceof Material.Field && ((Material.Field) view).plain))
            ((TextView) view).setTextColor(color(node, name));
        if (name != null && !name.isEmpty() && has(node, "background-color")) {
            if (view instanceof Button) {
                ((Button) view).setTextColor(color(node, name));
                ((Button) view).setMinWidth(0);
            }
            if (view instanceof Material.RichButton && ((Material.RichButton) view).inline != null)
                ((Material.RichButton) view).inline.setTextColor(color(node, name));
        }

        if (view instanceof Button && (tokens.containsKey("AccentColor")
                || hasAncestorProperty(node, "accent-color"))
                && decode(Native.buttonStyle(node)).equals("filled")
                && view.getBackground() instanceof RippleDrawable) {
            var background = ((RippleDrawable) view.getBackground()).getDrawable(0);
            if (background instanceof GradientDrawable) {
                int tint = color(node, "AccentColor");
                ((GradientDrawable) background).setColor(tint);
                ((Button) view).setTextColor(Color.luminance(tint) > .179f ? Color.BLACK : Color.WHITE);
            }
        }
        if (view instanceof Swatch) {
            ((Swatch) view).update(color(node, "swatch.fill"), px(resolve(node, "swatch.inset")),
                    color(node, "Swatch.ring"), px(resolve(node, "Swatch.ringWidth")));
        } else if (view instanceof Charts.Shape) {
            ((Charts.Shape) view).update(charts, this, node, prop(parent, "viewBox"));
        } else if (styles.get(node) != null) {
            layout(node, view);
            background(node, view);
        }
        if ((logical[node] & LOGICAL_PADDING) != 0) logicalPadding(node, view);
        if (simpleColors && view instanceof Orientation.Scroller) {
            // Plain canvas scrolls clip at the viewport edge, padding included.
            Orientation.Scroller scroll = (Orientation.Scroller) view;
            scroll.setClipToPadding(false);
            scroll.setVerticalScrollBarEnabled(false);
        }
        // ExactCanvasView uses singleLineMetrics, rounded up in logical pixels.
        if (simpleColors && view instanceof TextView && Native.kind(node) == Native.TEXT
                && !has(node, "line-height") && !has(node, "min-height") && !(view instanceof TextFlow)
                && (has(node, "font-size") || Native.fontSize(node) > 0)) {
            TextView text = (TextView) view;
            float step = (text.getPaint().descent() - text.getPaint().ascent()) / metrics.density;
            int line = Math.round((float) Math.ceil(step) * metrics.density)
                    + text.getPaddingTop() + text.getPaddingBottom();
            if (text.getMinHeight() != line) text.setMinHeight(line);
        }
    }

    boolean hasAncestorProperty(int node, String key) {
        for (int p = node; p >= 0; p = Native.parent(p)) if (has(p, key)) return true;
        return false;
    }

    private void layout(int node, View view) {
        if (has(node, "opacity")) view.setAlpha(Math.max(0, Math.min(1, number(prop(node, "opacity")))));
        if (has(node, "aria-hidden"))
            view.setImportantForAccessibility("true".equals(prop(node, "aria-hidden"))
                    ? View.IMPORTANT_FOR_ACCESSIBILITY_NO_HIDE_DESCENDANTS : View.IMPORTANT_FOR_ACCESSIBILITY_AUTO);
        if (has(node, "aria-busy")) view.setStateDescription("true".equals(prop(node, "aria-busy")) ? "Busy" : null);
        if (has(node, "min-height") && prop(node, "min-height").endsWith("px"))
            view.setMinimumHeight(Math.round(px(prop(node, "min-height"))));
        // A root-font length remains fixed even if this plan also reads the viewport.
        String authoredWidth = prop(node, "width");
        if ((authoredWidth.endsWith("rem") || authoredWidth.endsWith("px") && Native.wantsViewport() == 0)
                && view.getLayoutParams() != null && Native.absolute(node) == 0) {
            int width = Math.round(px(authoredWidth));
            if (view.getLayoutParams().width != width) {
                view.getLayoutParams().width = width;
                view.requestLayout();
            }
        }
        String left = prop(node, "padding-left"), right = prop(node, "padding-right");
        String bottom = prop(node, "padding-bottom");
        if (!left.isEmpty() || !right.isEmpty() || !bottom.isEmpty()) {
            view.setPadding(left.isEmpty() ? view.getPaddingLeft() : Math.round(px(left)),
                    has(node, "padding-top") ? Math.round(px(prop(node, "padding-top"))) : view.getPaddingTop(),
                    right.isEmpty() ? view.getPaddingRight() : Math.round(px(right)),
                    bottom.isEmpty() ? view.getPaddingBottom() : Math.round(px(bottom)));
        }
        if (view instanceof Material.RichButton && !prop(node, "background-color").isEmpty()) {
            view.setMinimumHeight(0);
            if (view.getBackground() instanceof RippleDrawable) view.setForeground(view.getBackground());
        }
        if (view instanceof LinearLayout) {
            LinearLayout box = (LinearLayout) view;
            String direction = prop(node, "flex-direction");
            if (!direction.isEmpty()) {
                box.setOrientation(direction.startsWith("row") ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
            }
            String align = prop(node, "align-items"), justify = prop(node, "justify-content");
            boolean row = box.getOrientation() == LinearLayout.HORIZONTAL;
            if (align.equals("center")) {
                if (row) box.setVerticalGravity(Gravity.CENTER_VERTICAL);
                else box.setHorizontalGravity(Gravity.CENTER_HORIZONTAL);
            }
            if (align.equals("flex-end")) box.setHorizontalGravity(Gravity.END);
            if (justify.equals("center")) {
                if (row) box.setHorizontalGravity(Gravity.CENTER_HORIZONTAL);
                else box.setVerticalGravity(Gravity.CENTER_VERTICAL);
            }
            if (justify.equals("flex-end")) box.setHorizontalGravity(Gravity.END);
            if (justify.equals("flex-start")) box.setHorizontalGravity(Gravity.START);
        }
        if (view instanceof TextView) {
            TextView text = (TextView) view;
            if (view instanceof Button && ("none".equals(prop(node, "appearance"))
                    || tokens.containsKey(decode(Native.color(node))))) {
                if (foreground[node] != null && !foreground[node].isEmpty() && !inherited(node, foreground[node]))
                    text.setTextColor(color(node, foreground[node]));
                if ("none".equals(prop(node, "appearance"))) {
                    text.setBackground(null);
                    text.setPadding(0, 0, 0, 0);
                    text.setMinimumWidth(0);
                    text.setMinWidth(0);
                } else if (text.getBackground() instanceof RippleDrawable && has(node, "border-radius")
                        && !inherited(node, prop(node, "border-radius"))) {
                    var drawable = ((RippleDrawable)text.getBackground()).getDrawable(0);
                    if (drawable instanceof GradientDrawable)
                        ((GradientDrawable)drawable).setCornerRadius(px(resolve(node, prop(node, "border-radius"))));
                }
            }
            if (has(node, "line-clamp")) {
                int lines = Math.round(number(prop(node, "line-clamp")));
                if (lines > 0) {
                    text.setMaxLines(lines);
                    text.setEllipsize(android.text.TextUtils.TruncateAt.END);
                }
            }
            String minimum = prop(node, "min-height");
            if (minimum.endsWith("lh"))
                text.setMinLines(Math.round(number(minimum.substring(0, minimum.length() - 2))));
            String decoration = prop(node, "text-decoration-line");
            if (decoration.isEmpty()) decoration = prop(node, "text-decoration");
            if (prop(node, "text-wrap").equals("balance"))
                text.setBreakStrategy(android.text.Layout.BREAK_STRATEGY_BALANCED);
            if (prop(node, "direction").equals("rtl")) text.setTextDirection(View.TEXT_DIRECTION_RTL);
            if ("ui-monospace".equals(prop(node, "font-family")) || "monospace".equals(prop(node, "font-family")))
                text.setTypeface(Typeface.MONOSPACE);
            if (prop(node, "font-family").equals("ui-serif")) text.setTypeface(Typeface.SERIF);
            if (decoration.equals("line-through")) text.setPaintFlags(text.getPaintFlags() | Paint.STRIKE_THRU_TEXT_FLAG);
            if (decoration.equals("underline")) text.setPaintFlags(text.getPaintFlags() | Paint.UNDERLINE_TEXT_FLAG);
            String size = prop(node, "font-size");
            if (!size.isEmpty()) text.setTextSize(TypedValue.COMPLEX_UNIT_PX, px(size));
            int weight = (int) number(prop(node, "font-weight"));
            if (weight >= 1 && weight <= 1000)
                text.setTypeface(Typeface.create(Typeface.DEFAULT, weight, false));
            if ("italic".equals(prop(node, "font-style")))
                text.setTypeface(Typeface.create(text.getTypeface(), Typeface.ITALIC));
            String spacing = prop(node, "letter-spacing");
            if (!spacing.isEmpty() && text.getTextSize() > 0)
                text.setLetterSpacing(px(spacing) / text.getTextSize());
            if (prop(node, "white-space").equals("nowrap")) {
                text.setSingleLine();
                if ("ellipsis".equals(prop(node, "text-overflow")))
                    text.setEllipsize(android.text.TextUtils.TruncateAt.END);
            }
            if (prop(node, "font-family").equals("serif")) {
                text.setTypeface(Typeface.SERIF, prop(node, "font-style").equals("italic")
                        ? Typeface.ITALIC : Typeface.NORMAL);
                text.setIncludeFontPadding(false);
            }
            if (prop(node, "text-align").equals("center")) text.setGravity(Gravity.CENTER_HORIZONTAL);
            String rawHeight = prop(node, "line-height");
            float line = number(rawHeight);
            if (line > 0 && !(view instanceof TextFlow)) {
                float pitch = rawHeight.endsWith("px") ? px(rawHeight) : line * text.getTextSize();
                if (text instanceof Material.CanvasLabel) ((Material.CanvasLabel) text).setPitch(pitch);
                else text.setLineHeight(Math.round(pitch));
            }
        }
    }

    private void background(int node, View view) {
        String fill = prop(node, "background-color"), image = prop(node, "background-image");
        String line = prop(node, "border-color");
        String border = prop(node, "border");
        if (fill.isEmpty() && image.isEmpty() && line.isEmpty() && border.isEmpty()) return;
        Surface surface = view.getBackground() instanceof Surface ? (Surface) view.getBackground() : new Surface();
        surface.setCornerRadius(px(resolve(node, prop(node, "border-radius"))));
        if (!border.isEmpty()) {
            String[] parts = border.split("\\s+", 3);
            if (parts.length == 3 && parts[1].equals("solid")) {
                int width = Math.round(px(parts[0]));
                surface.setStroke(width, color(node, parts[2]));
                view.setPadding(width, width, width, width);
            }
        }
        if (!line.isEmpty()) {
            float bottom = px(prop(node, "border-bottom-width"));
            if (bottom > 0) {
                if (surface.divider == null) surface.divider = new Paint(Paint.ANTI_ALIAS_FLAG);
                surface.divider.setColor(color(node, line));
                surface.divider.setStrokeWidth(bottom);
            } else surface.setStroke(Math.round(px(prop(node, "border-width"))), color(node, line));
        }
        if (image.startsWith("linear-gradient(") && image.endsWith(")")) {
            String[] parts = image.substring(16, image.length() - 1).split(",");
            if (parts.length >= 3 && parts[0].trim().equals("90deg")) {
                surface.setOrientation(GradientDrawable.Orientation.LEFT_RIGHT);
                int[] colors = new int[parts.length - 1];
                for (int j = 1; j < parts.length; j++) colors[j - 1] = color(node, parts[j].trim());
                surface.setColors(colors);
            }
        } else {
            String transition = prop(node, "transition");
            int ms = 0;
            if (transition.startsWith("background-color ") && transition.endsWith("ms"))
                ms = (int) number(transition.substring(17, transition.length() - 2));
            surface.fill(color(node, fill), ms);
        }
        String shadow = prop(node, "box-shadow"), filter = prop(node, "filter");
        if (filter.startsWith("drop-shadow(") && filter.endsWith(")") && !prop(node, "transition").startsWith("filter "))
            shadow = filter.substring(12, filter.length() - 1);
        if (!shadow.isEmpty()) {
            String[] parts = shadow.split("\\s+", 4);
            if (parts.length == 4) {
                if (surface.shadow == null) surface.shadow = new Paint(Paint.ANTI_ALIAS_FLAG);
                surface.shadow.setShadowLayer(px(parts[2]), px(parts[0]), px(parts[1]), color(node, parts[3]));
                if (view.getParent() instanceof ViewGroup) {
                    ViewGroup parent = (ViewGroup) view.getParent();
                    parent.setClipChildren(false);
                    parent.setClipToPadding(false);
                }
            }
        }
        if (view.getBackground() != surface) view.setBackground(surface);
        if (surface.getCornerRadius() > 0 && (view instanceof Motion.Image || prop(node, "overflow").equals("hidden")))
            view.setClipToOutline(true);
    }

    static final class Surface extends GradientDrawable {
        Paint shadow, divider, filtered;
        private Paint box;
        private float line;
        private int outline;
        private boolean nativeField;
        float flexWidth;
        private Path border;
        private float[] inset;
        private ValueAnimator transition;
        private int target;

        void canvasBox(float width, int color, boolean field) {
            if (box == null) box = new Paint(Paint.ANTI_ALIAS_FLAG);
            line = width;
            outline = color;
            nativeField = field;
        }

        // CanvasTouchMath fills to the outer edge, then insets both the
        // stroke and the corner radius by half the border width.
        private void drawBox(Canvas canvas) {
            Rect bounds = getBounds();
            float right = flexWidth > 0 ? bounds.left + flexWidth : bounds.right;
            float radius = getCornerRadius();
            if (getColor() != null) {
                box.setStyle(Paint.Style.FILL);
                box.setColor(getColor().getDefaultColor());
                canvas.drawRoundRect(bounds.left, bounds.top, right, bounds.bottom, radius, radius, box);
            }
            if (line > 0) {
                float half = line / 2;
                float inner = Math.max(0, radius - half);
                box.setStyle(Paint.Style.STROKE);
                box.setStrokeWidth(line);
                box.setColor(outline);
                canvas.drawRoundRect(bounds.left + half, bounds.top + half, right - half, bounds.bottom - half,
                        inner, inner, box);
            }
        }

        void fill(int value, int duration) {
            if (getColor() != null && target == value) return;
            target = value;
            if (transition != null) transition.cancel();
            if (duration <= 0 || getColor() == null || !ValueAnimator.areAnimatorsEnabled()) {
                setColor(value);
                return;
            }
            transition = ValueAnimator.ofArgb(getColor().getDefaultColor(), value);
            transition.setDuration(duration);
            transition.addUpdateListener(frame -> setColor((int) frame.getAnimatedValue()));
            transition.start();
        }

        @Override public void draw(Canvas canvas) {
            if (box != null) {
                drawBox(canvas);
                // ExactFieldHost draws a native EditText over the canvas.
                if (!nativeField) return;
                int save = canvas.save();
                canvas.clipRect(getBounds());
                super.draw(canvas);
                canvas.restoreToCount(save);
                return;
            }
            if (shadow != null) {
                Rect r = getBounds();
                canvas.drawRoundRect(r.left, r.top, r.right, r.bottom, getCornerRadius(), getCornerRadius(), shadow);
            }
            if (filtered == null) super.draw(canvas);
            else {
                Rect r = getBounds();
                canvas.drawRoundRect(r.left, r.top, r.right, r.bottom, getCornerRadius(), getCornerRadius(), filtered);
            }
            if (divider != null) {
                Rect box = getBounds();
                float width = divider.getStrokeWidth();
                float radius = Math.min(getCornerRadius(), Math.min(box.width(), box.height()) / 2f);
                if (radius <= 0) {
                    canvas.drawRect(box.left, box.bottom - width, box.right, box.bottom, divider);
                    return;
                }
                // A rounded divider follows the area between the outer edge and
                // the inner shape, whose bottom radii shrink only vertically.
                if (border == null) {
                    border = new Path();
                    inset = new float[8];
                }
                border.rewind();
                border.addRoundRect(box.left, box.top, box.right, box.bottom, radius, radius, Path.Direction.CW);
                if (width < box.height()) {
                    java.util.Arrays.fill(inset, radius);
                    inset[5] = inset[7] = Math.max(0f, radius - width);
                    border.addRoundRect(box.left, box.top, box.right, box.bottom - width, inset, Path.Direction.CCW);
                }
                canvas.drawPath(border, divider);
            }
        }
    }


    // Android's hatch in apps/forma-host/modules/android/Hatches.kt draws
    // and logs its resolved inputs. The Apple module alone sends messages.
    static final class Swatch extends View {
        private final int node;
        private final Paint paint = new Paint();
        private boolean changed;
        private int drawn;
        int fill, ring;
        float inset, ringWidth;

        Swatch(Context context, int node) {
            super(context);
            this.node = node;
        }

        void update(int fill, float inset, int ring, float ringWidth) {
            if (this.fill == fill && this.inset == inset && this.ring == ring && this.ringWidth == ringWidth) return;
            this.fill = fill;
            this.inset = inset;
            this.ring = ring;
            this.ringWidth = ringWidth;
            changed = true;
            invalidate();
        }

        @Override protected void onDraw(Canvas canvas) {
            paint.setColor(fill);
            paint.setStyle(Paint.Style.FILL);
            canvas.drawRect(inset, inset, getWidth() - inset, getHeight() - inset, paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(ringWidth);
            paint.setColor(ring);
            float edge = inset + ringWidth / 2;
            canvas.drawRect(edge, edge, getWidth() - edge, getHeight() - edge, paint);
            drawn++;
            if (changed) {
                changed = false;
                Log.i("ExactForma", String.format(Locale.ROOT, "swatch #%d #%08x inset %dpx ring #%08x %dpx ×%d",
                        node, fill, (int) inset, ring, (int) ringWidth, drawn));
            }
        }
    }
}
