package dev.exact.c23;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.Path;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.ShapeDrawable;
import android.graphics.drawable.shapes.PathShape;
import android.net.Uri;
import android.text.InputFilter;
import android.text.InputType;
import android.text.SpannableStringBuilder;
import android.text.Spanned;
import android.text.style.ForegroundColorSpan;
import android.text.style.StrikethroughSpan;
import android.text.style.StyleSpan;
import android.text.style.TypefaceSpan;
import android.text.style.UnderlineSpan;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.HapticFeedbackConstants;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.EditText;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.PopupWindow;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Locale;
import org.json.JSONException;
import org.json.JSONObject;
import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

// Host controls and one-shot actions. Popovers exist in the Contract
// while their route exists, but attach only to a separate anchored window.
final class Surfaces {
    private final Main main;
    private final Forma forma;
    private final Material material;
    private final Runnable refresh;
    private final HashMap<String, Popover> panels = new HashMap<>();
    private PopupWindow popup;
    private int anchor = -1;

    Surfaces(Main main, Forma forma, Material material, Runnable refresh) {
        this.main = main;
        this.forma = forma;
        this.material = material;
        this.refresh = refresh;
    }

    private int dp(int value) { return Math.round(value * main.getResources().getDisplayMetrics().density); }

    static class Popover extends LinearLayout {
        Popover(Context context) {
            super(context);
            setOrientation(VERTICAL);
        }
    }

    boolean dismiss() {
        if (popup == null) return false;
        popup.dismiss();
        popup = null;
        anchor = -1;
        return true;
    }

    void show(int i, View source, String id) {
        Popover panel = panels.get(id);
        if (panel == null) return;
        dismiss();
        if (panel.getParent() instanceof ViewGroup) ((ViewGroup)panel.getParent()).removeView(panel);
        ScrollView content = new ScrollView(main);
        content.addView(panel, MATCH_PARENT, WRAP_CONTENT);
        int screen = main.getResources().getDisplayMetrics().widthPixels;
        PopupWindow window = new PopupWindow(content, Math.min(dp(320), Math.max(1, screen - dp(32))),
                WRAP_CONTENT, true);
        GradientDrawable surface = new GradientDrawable();
        surface.setColor(material.surface);
        surface.setCornerRadius(dp(16));
        window.setBackgroundDrawable(surface);
        window.setElevation(dp(8));
        window.setOutsideTouchable(true);
        window.setOnDismissListener(() -> {
            content.removeView(panel);
            if (popup == window) {
                popup = null;
                anchor = -1;
            }
        });
        popup = window;
        anchor = i;
        window.showAsDropDown(source, 0, 0, Gravity.END);
    }

    View create(int i) {
        if (forma.has(i, "popover")) {
            Popover panel = new Popover(main);
            int inset = dp("menu".equals(decode(Native.role(i))) ? 8 : 16);
            panel.setPadding(inset, inset, inset, inset);
            panels.put(decode(Native.domId(i)), panel);
            return panel;
        }
        if (forma.prop(i, "display").equals("grid")) {
            String columns = forma.prop(i, "grid-template-columns");
            int minimum = 0;
            int start = columns.indexOf("minmax(");
            int end = columns.indexOf(',', start);
            if (columns.contains("auto-fill") && start >= 0 && end > start) {
                String value = columns.substring(start + 7, end).trim();
                float size = value.endsWith("rem") ? 16 * Forma.number(value.substring(0, value.length() - 3))
                        : Forma.number(value);
                minimum = dp(Math.round(size));
            }
            return new Grid(main, dp(Native.gap(i)), minimum);
        }
        if (forma.has(i, "column-gap") && "wrap".equals(forma.prop(i, "flex-wrap")))
            return new Orientation.Wrap(main, dp(Math.round(Forma.number(forma.prop(i, "column-gap")))),
                    dp(Math.round(Forma.number(forma.prop(i, "row-gap")))));
        String tag = decode(Native.tag(i));
        if ("canvas".equals(tag) && "meter".equals(forma.prop(i, "surface"))) return new Meter(i);
        if ("paragraph".equals(tag)) return new Paragraph(i);
        if ("list".equals(tag) && forma.has(i, "listStyle")) return new Sections(i);
        if ("section".equals(tag) && insetList(Native.parent(i))) return new InsetGroup(i);
        if ("header".equals(tag) && "section".equals(decode(Native.tag(Native.parent(i)))))
            return new SectionTitle(i);
        if ("image".equals(tag) && "symbol:sf/star".equals(decode(Native.icon(i)))) {
            ImageView star = new ImageView(main);
            star.setImageResource(android.R.drawable.btn_star_big_on);
            star.setImportantForAccessibility(View.IMPORTANT_FOR_ACCESSIBILITY_NO);
            return star;
        }
        if (tag.equals("range")) {
            SeekBar bar = new SeekBar(main);
            bar.setMin(Math.round(Forma.number(forma.prop(i, "min"))));
            bar.setMax(Math.round(Forma.number(forma.prop(i, "max"))));
            bar.setProgress(Math.round(Forma.number(forma.prop(i, "value"))));
            bar.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onProgressChanged(SeekBar view, int value, boolean user) {
                    if (user && Native.input(i, Integer.toString(value).getBytes(StandardCharsets.UTF_8)) != 0)
                        refresh.run();
                }
                public void onStartTrackingTouch(SeekBar view) {}
                public void onStopTrackingTouch(SeekBar view) {}
            });
            return bar;
        }
        if (tag.equals("progress")) return material.new Progress(!forma.has(i, "value"));
        if (tag.equals("hr")) {
            View line = new View(main);
            line.setMinimumHeight(dp(1));
            line.setBackgroundColor(material.outline);
            return line;
        }
        return null;
    }

    void field(int i, EditText view) {
        int max = Math.round(Forma.number(forma.prop(i, "maxlength")));
        if (max > 0) view.setFilters(new InputFilter[]{new InputFilter.LengthFilter(max)});
    }

    void attach(int i, View view) {
        if ((Native.eventMask(i) & 4096) != 0)
            view.setOnHoverListener((v, e) -> {
                int action = e.getActionMasked();
                if (action == MotionEvent.ACTION_HOVER_ENTER || action == MotionEvent.ACTION_HOVER_EXIT) {
                    String inside = action == MotionEvent.ACTION_HOVER_ENTER ? "true" : "false";
                    Native.clock();
                    if (Native.event(i, 4096, inside.getBytes(StandardCharsets.UTF_8)) != 0) refresh.run();
                }
                return true;
            });
        if (view instanceof Button || view instanceof Material.RichButton)
            for (int p = i; p >= 0; p = Native.parent(p)) {
                String behavior = forma.prop(p, "pointer-events");
                if (behavior.isEmpty()) continue;
                if ("none".equals(behavior)) {
                    view.setOnClickListener(null);
                    view.setClickable(false);
                }
                break;
            }
        if (Native.pressed(i) >= 0 && !(view instanceof Material.IconButton))
            view.setAccessibilityDelegate(new View.AccessibilityDelegate() {
                @Override public void onInitializeAccessibilityNodeInfo(View control,
                        android.view.accessibility.AccessibilityNodeInfo info) {
                    super.onInitializeAccessibilityNodeInfo(control, info);
                    info.setCheckable(true);
                    info.setChecked(Native.pressed(i) == 1);
                }
            });
        if (view instanceof Orientation.Panel)
            ((Orientation.Panel)view).alert = "alertdialog".equals(decode(Native.role(i)));
        if (forma.has(i, "popovertarget") || forma.has(i, "-exact-press-haptic")) {
            view.setOnClickListener(v -> {
                String id = forma.prop(i, "popovertarget");
                if (!id.isEmpty()) {
                    if ("hide".equals(forma.prop(i, "popovertargetaction"))) dismiss();
                    else show(i, v, id);
                }
                if (!forma.prop(i, "-exact-press-haptic").isEmpty())
                    v.performHapticFeedback(HapticFeedbackConstants.LONG_PRESS);
                Native.clock();
                if (Native.press(i) != 0) refresh.run();
            });
        }
        if ((Native.eventMask(i) & Native.CONTEXTMENU) != 0)
            view.setOnLongClickListener(v -> {
                Native.clock();
                if (Native.event(i, Native.CONTEXTMENU, null) != 0) refresh.run();
                show(i, v, forma.prop(i, "contextPopover"));
                return true;
            });
        if (forma.has(i, "href")) {
            view.setFocusable(true);
            view.setScreenReaderFocusable(true);
            view.setOnClickListener(v -> {
                String href = forma.prop(i, "href");
                if (href.startsWith("/") && !href.startsWith("//")) {
                    Native.clock();
                    if (Native.press(i) != 0) refresh.run();
                } else open(href);
            });
        }
        if (view instanceof Button) {
            Button button = (Button)view;
            if ("menu".equals(decode(Native.role(Native.parent(i)))))
                button.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
            String icon = decode(Native.icon(i));
            if ("symbol:more".equals(icon) || "symbol:pencil".equals(icon)) {
                Path shape = new Path();
                if ("symbol:more".equals(icon)) {
                    for (int y = 5; y < 21; y += 7) shape.addCircle(12, y, 2, Path.Direction.CW);
                    button.setPadding(dp(10), dp(10), dp(10), dp(10));
                    button.setMinWidth(dp(44));
                } else {
                    shape.moveTo(4, 16);
                    shape.lineTo(17, 3);
                    shape.lineTo(21, 7);
                    shape.lineTo(8, 20);
                    shape.lineTo(4, 20);
                    shape.close();
                }
                ShapeDrawable drawable = new ShapeDrawable(new PathShape(shape, 24, 24));
                drawable.setBounds(0, 0, dp(22), dp(22));
                drawable.setTint(material.ink);
                button.setCompoundDrawablesRelative(drawable, null, null, null);
                button.setCompoundDrawablePadding(dp(8));
            }
        }
    }

    void update(int i, View view) {
        if ("alert".equals(decode(Native.role(i))))
            view.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE);
        if (view instanceof Meter) ((Meter)view).update();
        if ("alertdialog".equals(decode(Native.role(i)))) view.setAccessibilityPaneTitle(decode(Native.label(i)));
        if (view instanceof Paragraph) ((Paragraph)view).build();
        if (view instanceof Material.Field) updateField(i, (Material.Field)view);
        if (view instanceof Shared.Tray) ((Shared.Tray)view).update(i, forma);
        if (view instanceof SectionTitle) ((SectionTitle)view).sync();
        if (Native.pressed(i) >= 0 && !(view instanceof Material.IconButton))
            view.setSelected(Native.pressed(i) == 1);
        if (view instanceof Button && "true".equals(forma.prop(i, "destructive")))
            ((Button)view).setTextColor(forma.color(i, "-exact-system-red"));
        int parent = Native.parent(i);
        if (view instanceof TextView && parent >= 0 && forma.has(parent, "href")
                && decode(Native.color(i)).isEmpty() && !forma.has(i, "color")) {
            TextView link = (TextView)view;
            String color = decode(Native.color(parent));
            link.setTextColor(forma.color(i, color.isEmpty() ? "LinkText" : color));
            if (!forma.simpleColors) link.setPaintFlags(link.getPaintFlags() | Paint.UNDERLINE_TEXT_FLAG);
        }
        if (view instanceof Material.Progress) ((Material.Progress)view).update(i, forma);
        if (view instanceof SeekBar && forma.has(i, "value")) {
            SeekBar bar = (SeekBar)view;
            ColorStateList tint = ColorStateList.valueOf(forma.color(i, "AccentColor"));
            bar.setProgressTintList(tint);
            bar.setThumbTintList(tint);
            bar.setMin(Math.round(Forma.number(forma.prop(i, "min"))));
            bar.setMax(Math.round(Forma.number(forma.prop(i, "max"))));
            if (!bar.isPressed()) bar.setProgress(Math.round(Forma.number(forma.prop(i, "value"))));
        }
        if (view instanceof Switch && forma.hasAncestorProperty(i, "accent-color")) {
            Switch toggle = (Switch)view;
            int accent = forma.color(i, "AccentColor");
            toggle.setTrackTintList(ColorStateList.valueOf(accent));
        }
        if (view instanceof Material.Mark) ((Material.Mark)view).accent = forma.color(i, "AccentColor");
        if (view instanceof Material.Radio) ((Material.Radio)view).accent = forma.color(i, "AccentColor");
    }

    private void updateField(int i, Material.Field field) {
        if (forma.has(i, "placeholder-color")) {
            String color = forma.prop(i, "placeholder-color");
            field.setHintTextColor(color.isEmpty() ? field.defaultHints
                    : ColorStateList.valueOf(forma.color(i, color)));
        }
        boolean multiline = "textarea".equals(decode(Native.tag(i)));
        String kind = multiline ? "text" : forma.prop(i, "type").toLowerCase(Locale.ROOT);
        String mode = forma.prop(i, "inputmode").toLowerCase(Locale.ROOT);
        boolean secure = "password".equals(kind);
        // The scene chooses defaults from the field type before applying
        // the keyboard override. An email keyboard alone is still a text field.
        boolean special = secure || "email".equals(kind) || "url".equals(kind);
        String complete = forma.prop(i, "autocomplete").trim().toLowerCase(Locale.ROOT);
        boolean off = "off".equals(complete);
        boolean noCorrections = special || off || "off".equals(forma.prop(i, "autocorrect"));
        boolean noSpelling = off || "false".equals(forma.prop(i, "spellcheck"));
        field.setShowSoftInputOnFocus(!"none".equals(mode) && !"true".equals(forma.prop(i, "readonly")));
        int type = keyboard(kind, mode, secure);
        if (!secure && (type & InputType.TYPE_MASK_CLASS) == InputType.TYPE_CLASS_TEXT) {
            if (!special && (type & InputType.TYPE_MASK_VARIATION) == 0)
                switch (forma.prop(i, "autocapitalize").toLowerCase(Locale.ROOT)) {
                    case "characters": type |= InputType.TYPE_TEXT_FLAG_CAP_CHARACTERS; break;
                    case "words": type |= InputType.TYPE_TEXT_FLAG_CAP_WORDS; break;
                    case "":
                    case "on":
                    case "sentences": type |= InputType.TYPE_TEXT_FLAG_CAP_SENTENCES; break;
                }
            if (noCorrections || noSpelling) type |= InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            if (multiline) type |= InputType.TYPE_TEXT_FLAG_MULTI_LINE;
        }
        if (field.getInputType() != type) {
            // setInputType changes the font and can move the cursor on a reveal.
            Typeface face = field.getTypeface();
            int start = field.getSelectionStart(), end = field.getSelectionEnd();
            field.setInputType(type);
            if (multiline && field.isSingleLine()) field.setSingleLine(false);
            if (face != null) field.setTypeface(face);
            if (start >= 0 && end >= 0) field.setSelection(start, end);
        }
        int ime;
        switch (forma.prop(i, "enterkeyhint").toLowerCase(Locale.ROOT)) {
            case "next": ime = EditorInfo.IME_ACTION_NEXT; break;
            case "done": ime = EditorInfo.IME_ACTION_DONE; break;
            case "send": ime = EditorInfo.IME_ACTION_SEND; break;
            case "go": ime = EditorInfo.IME_ACTION_GO; break;
            case "search": ime = EditorInfo.IME_ACTION_SEARCH; break;
            case "enter": ime = EditorInfo.IME_ACTION_UNSPECIFIED; break;
            default: ime = multiline ? EditorInfo.IME_ACTION_UNSPECIFIED :
                    "search".equals(kind) ? EditorInfo.IME_ACTION_SEARCH : EditorInfo.IME_ACTION_DONE;
        }
        ime |= EditorInfo.IME_FLAG_NO_EXTRACT_UI;
        if (secure) ime |= EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING;
        if (field.getImeOptions() != ime) field.setImeOptions(ime);
        String content = autofillContent(complete, kind);
        String hint = autofillHint(content);
        boolean disabled = (content.isEmpty() || off) && noCorrections && noSpelling;
        field.setImportantForAutofill(hint != null ? View.IMPORTANT_FOR_AUTOFILL_YES
                : disabled ? View.IMPORTANT_FOR_AUTOFILL_NO : View.IMPORTANT_FOR_AUTOFILL_AUTO);
        field.setAutofillHints(hint == null ? null : new String[]{hint});
    }

    // The last token selects the field after optional section, address
    // and contact qualifiers. WebAuthn may follow the field name.
    private static String autofillContent(String value, String kind) {
        if (value.endsWith("webauthn")) value = value.replaceFirst("(?:^|\\s)webauthn$", "").trim();
        int end = value.length();
        while (end > 0 && !Character.isWhitespace(value.charAt(end - 1))) --end;
        String token = value.substring(end);
        if (!token.isEmpty() && !"on".equals(token)) return token;
        if ("password".equals(kind)) return "current-password";
        if ("email".equals(kind)) return "email";
        return "";
    }

    private static String autofillHint(String content) {
        switch (content) {
            case "name": return View.AUTOFILL_HINT_NAME;
            case "username": return View.AUTOFILL_HINT_USERNAME;
            case "current-password":
            case "new-password": return View.AUTOFILL_HINT_PASSWORD;
            case "one-time-code": return "smsOTPCode";
            case "street-address": return View.AUTOFILL_HINT_POSTAL_ADDRESS;
            case "postal-code": return View.AUTOFILL_HINT_POSTAL_CODE;
            case "tel": return View.AUTOFILL_HINT_PHONE;
            case "email": return View.AUTOFILL_HINT_EMAIL_ADDRESS;
            default: return null;
        }
    }

    // FieldTraits.kt gives password masking priority over keyboard hints.
    // Only a numeric PIN has a separate secure Android input class.
    private static int keyboard(String kind, String mode, boolean secure) {
        if (secure) return "numeric".equals(mode)
                ? InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_VARIATION_PASSWORD
                : InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD
                    | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
        switch (mode.isEmpty() ? kind : mode) {
            case "email": return InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS;
            case "url": return InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI;
            case "numeric": return InputType.TYPE_CLASS_NUMBER;
            case "decimal": return InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL;
            case "tel": return InputType.TYPE_CLASS_PHONE;
            case "number": return InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL
                    | InputType.TYPE_NUMBER_FLAG_SIGNED;
            default: return InputType.TYPE_CLASS_TEXT;
        }
    }

    // Draw the same two solid colors as the original meter surface. The
    // percentage read by TalkBack describes the input before magnification.
    final class Meter extends View {
        final int node;
        private final Paint bar = new Paint();
        private float fraction;
        private double span;

        Meter(int node) {
            super(main);
            this.node = node;
            bar.setColor(0xff28b45a);
            setFocusable(true);
            setOnClickListener(v -> {
                Native.clock();
                if (Native.meterTap(node) != 0) refresh.run();
            });
        }

        void update() {
            float level = Forma.number(forma.prop(node, "level"));
            setStateDescription(Math.round(level * 100) + " percent");
            float next = (float)Native.meterFraction(node);
            if (fraction != next) {
                fraction = next;
                invalidate();
            }
        }

        @Override protected void onDraw(Canvas canvas) {
            canvas.drawColor(0xffcccccc);
            canvas.drawRect(0, 0, getWidth() * fraction, getHeight(), bar);
        }

        void failure(String reason) {
            Native.clock();
            if (Native.event(node, 32768, reason.getBytes(StandardCharsets.UTF_8)) != 0) refresh.run();
        }

        @Override public boolean onTouchEvent(MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                span = 0;
                getParent().requestDisallowInterceptTouchEvent(true);
                performClick();
            } else if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                span = 0;
                getParent().requestDisallowInterceptTouchEvent(false);
            } else if (action == MotionEvent.ACTION_POINTER_UP || event.getPointerCount() != 2) {
                span = 0;
            } else {
                double distance = Math.hypot(event.getX(1) - event.getX(0), event.getY(1) - event.getY(0));
                if (span > 0 && distance > 0 && distance != span) {
                    Native.clock();
                    if (Native.meterPinch(node, distance / span) != 0) refresh.run();
                    else failure("Invalid pinch scale");
                }
                span = distance;
            }
            return true;
        }
    }

    final class Paragraph extends TextView {
        final int node, end;

        Paragraph(int node) {
            super(main);
            this.node = node;
            int j = node + 1;
            while (j < Native.count() && Native.parent(j) == node) j++;
            end = j;
            setTextIsSelectable(true);
        }

        void build() {
            SpannableStringBuilder text = new SpannableStringBuilder();
            String base = decode(Native.color(node));
            if (!base.isEmpty()) setTextColor(forma.color(node, base));
            for (int i = node + 1; i < end; i++) {
                if (Native.visible(i) == 0) continue;
                int start = text.length();
                text.append(decode(Native.text(i)));
                if (start == text.length()) continue;
                int flags = Spanned.SPAN_EXCLUSIVE_EXCLUSIVE;
                String tag = decode(Native.tag(i));
                if ("strong".equals(tag) || "em".equals(tag))
                    text.setSpan(new StyleSpan("strong".equals(tag) ? Typeface.BOLD : Typeface.ITALIC),
                            start, text.length(), flags);
                String family = forma.prop(i, "font-family");
                if (!family.isEmpty()) text.setSpan(new TypefaceSpan(family.replace("ui-", "")),
                        start, text.length(), flags);
                String color = decode(Native.color(i));
                if (!color.isEmpty()) text.setSpan(new ForegroundColorSpan(forma.color(i, color)),
                        start, text.length(), flags);
                String decoration = forma.prop(i, "text-decoration");
                if ("line-through".equals(decoration))
                    text.setSpan(new StrikethroughSpan(), start, text.length(), flags);
                if ("underline".equals(decoration))
                    text.setSpan(new UnderlineSpan(), start, text.length(), flags);
            }
            setText(text);
        }
    }

    private boolean insetList(int node) {
        return node >= 0 && forma.simpleColors && "inset-grouped".equals(forma.prop(node, "listStyle"));
    }

    // grouped.rs places the rows in one rounded card below the section
    // heading. It occupies the list background outside the card.
    final class InsetGroup extends LinearLayout {
        private final Paint fill = new Paint(Paint.ANTI_ALIAS_FLAG);

        InsetGroup(int node) {
            super(main);
            setOrientation(VERTICAL);
            setPadding(dp(16), 0, dp(16), dp(17));
            fill.setColor(forma.color(node, "light-dark(#ffffff, #1c1c1e)"));
        }

        void attach(int node, View view) {
            if (view instanceof SectionTitle || "footer".equals(decode(Native.tag(node)))) return;
            int line = Math.round(android.util.TypedValue.applyDimension(
                    android.util.TypedValue.COMPLEX_UNIT_SP, 24, getResources().getDisplayMetrics()));
            view.setMinimumHeight(Math.max(view.getMinimumHeight(), Math.max(dp(52), line + dp(30))));
            view.setPadding(dp(16), dp(15), dp(16), dp(15));
            if (view instanceof LinearLayout) ((LinearLayout)view).setGravity(Gravity.CENTER_VERTICAL);
            if (view instanceof Button) {
                Button button = (Button)view;
                button.setGravity(Gravity.START | Gravity.CENTER_VERTICAL);
                if (decode(Native.color(node)).isEmpty()) button.setTextColor(forma.color(node, "AccentColor"));
            }
        }

        @Override protected void dispatchDraw(Canvas canvas) {
            View title = getChildAt(0);
            int top = title instanceof SectionTitle ? title.getBottom() : getPaddingTop();
            int r = dp(26);
            canvas.drawRoundRect(getPaddingLeft(), top, getWidth() - getPaddingRight(),
                    getHeight() - getPaddingBottom(), r, r, fill);
            super.dispatchDraw(canvas);
        }
    }

    final class SectionTitle extends LinearLayout {
        final int node;
        final boolean inset;
        boolean sticky;
        SectionTitle(int i) {
            super(main);
            node = i;
            setOrientation(VERTICAL);
            setAccessibilityHeading(true);
            inset = insetList(Native.parent(Native.parent(i)));
            if (inset) {
                setBackgroundColor(forma.color(i, "light-dark(#f2f2f7, #000000)"));
                setPadding(dp(16), dp(10), dp(16), dp(10));
            } else {
                setBackgroundColor(material.surface);
                setPadding(dp(8), dp(4), dp(8), dp(4));
            }
        }
        void sync() {
            // The Android canvas scrolls an inset group's title with its rows,
            // including when the Contract requests sticky positioning.
            sticky = !inset && "sticky".equals(forma.prop(node, "position"));
            setTranslationZ(sticky ? 1 : 0);
            if (!sticky) setTranslationY(0);
        }
    }

    final class Sections extends ScrollView {
        final LinearLayout content = new LinearLayout(main);
        Sections(int node) {
            super(main);
            if (insetList(node)) {
                setBackgroundColor(forma.color(node, "light-dark(#f2f2f7, #000000)"));
                setVerticalScrollBarEnabled(false);
            }
            content.setOrientation(LinearLayout.VERTICAL);
            addView(content, MATCH_PARENT, WRAP_CONTENT);
        }
        @Override protected void onScrollChanged(int x, int y, int oldX, int oldY) {
            super.onScrollChanged(x, y, oldX, oldY);
            pin(y);
        }
        @Override protected void onLayout(boolean changed, int l, int t, int r, int b) {
            super.onLayout(changed, l, t, r, b);
            pin(getScrollY());
        }
        private void pin(int y) {
            for (int j = 0; j < content.getChildCount(); j++) {
                if (!(content.getChildAt(j) instanceof ViewGroup)) continue;
                ViewGroup section = (ViewGroup)content.getChildAt(j);
                if (!(section.getChildAt(0) instanceof SectionTitle)) continue;
                SectionTitle header = (SectionTitle)section.getChildAt(0);
                if (header.sticky) header.setTranslationY(Math.max(0, Math.min(y - section.getTop(),
                        section.getHeight() - header.getHeight())));
            }
        }
    }

    private void open(String address) {
        Uri target = Uri.parse(address);
        String scheme = target.getScheme();
        String action;
        if ("https".equals(scheme) || "http".equals(scheme)) action = Intent.ACTION_VIEW;
        else if ("mailto".equals(scheme)) action = Intent.ACTION_SENDTO;
        else if ("tel".equals(scheme)) action = Intent.ACTION_DIAL;
        else return;
        try { main.startActivity(new Intent(action, target)); }
        catch (android.content.ActivityNotFoundException | SecurityException ignored) { /* No handler. */ }
    }

    private boolean drainingEffects;

    void sync() {
        if (anchor >= 0 && (Native.visible(anchor) == 0 || Native.dialog() >= 0)) dismiss();
        if (drainingEffects) return;
        drainingEffects = true;
        try { drainEffects(); }
        finally { drainingEffects = false; }
    }

    private void drainEffects() {
        // A focus listener may refresh synchronously and request another move.
        // Allow a full native queue of moves, then finish the other effects.
        int moves = 8;
        for (;;) {
            String kind = decode(Native.effectKind());
            if (kind.isEmpty()) break;
            String json = decode(Native.effectArgs());
            Native.effectPop();
            try {
                JSONObject args = new JSONObject(json);
                if (main.frame != null && main.frame.effect(kind, args)) continue;
                if (main.panes != null && main.panes.effect(kind, args)) continue;
                if (main.chat != null && main.chat.effect(kind, args)) continue;
                if (main.playlist != null && main.playlist.effect(kind,args)) continue;
                if (main.files != null && main.files.effect(kind,args)) continue;
                if (main.sheet != null && main.sheet.effect(kind,args)) continue;
                if (main.documentSave != null && main.documentSave.effect(kind,args)) continue;
                switch (kind) {
                    case "focus":
                    case "blur":
                        if (moves-- > 0) main.fieldCommand(args.optString("id", null), kind.equals("blur"));
                        break;
                    case "scrollIntoView":
                        main.scrollIntoView(args.getString("id"), args.getString("key"),
                                "end".equals(args.optString("block")));
                        break;
                    case "haptic":
                        main.getWindow().getDecorView().performHapticFeedback(HapticFeedbackConstants.CONFIRM);
                        break;
                    case "copyText":
                        main.getSystemService(ClipboardManager.class)
                                .setPrimaryClip(ClipData.newPlainText("", args.getString("text")));
                        break;
                    case "share":
                        Intent send = new Intent(Intent.ACTION_SEND).setType("text/plain")
                                .putExtra(Intent.EXTRA_SUBJECT, args.optString("title"))
                                .putExtra(Intent.EXTRA_TEXT, (args.optString("text") + "\n" + args.optString("url")).trim());
                        main.startActivity(Intent.createChooser(send, args.optString("title")));
                        break;
                    case "openURL": open(args.getString("url")); break;
                }
            } catch (JSONException | SecurityException | android.content.ActivityNotFoundException ignored) {
                // Missing system activity or unavailable clipboard. Do not repeat an effect.
            }
        }
    }

    // Equal-width cells in rows sized to their tallest visible child.
    private static final class Grid extends LinearLayout {
        private final int gap, minimum;
        Grid(Context context, int gap, int minimum) {
            super(context);
            setOrientation(VERTICAL);
            this.gap = gap;
            this.minimum = minimum;
        }

        private int run(int width, boolean layout) {
            int columns = minimum > 0 ? Math.max(1, (width + gap) / (minimum + gap)) : 2;
            int cell = Math.max(0, (width + gap) / columns - gap), y = 0, height = 0, count = 0;
            for (int i = 0; i < getChildCount(); i++) {
                View child = getChildAt(i);
                if (child.getVisibility() == GONE) continue;
                int x = (count % columns) * (cell + gap);
                if (!layout) child.measure(MeasureSpec.makeMeasureSpec(cell, MeasureSpec.EXACTLY),
                        MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED));
                if (count % columns == 0 && count != 0) {
                    y += height + gap;
                    height = 0;
                }
                height = Math.max(height, child.getMeasuredHeight());
                if (layout) child.layout(x, y, x + cell, y + child.getMeasuredHeight());
                count++;
            }
            return y + height;
        }
        @Override protected void onMeasure(int w, int h) {
            int width = MeasureSpec.getSize(w);
            setMeasuredDimension(width, resolveSize(run(width, false), h));
        }
        @Override protected void onLayout(boolean changed, int x, int y, int r, int b) { run(r - x, true); }
    }
}
