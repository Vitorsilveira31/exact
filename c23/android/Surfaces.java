package dev.exact.c23;

import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.res.ColorStateList;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.ShapeDrawable;
import android.graphics.drawable.shapes.PathShape;
import android.net.Uri;
import android.text.InputFilter;
import android.text.InputType;
import android.view.Gravity;
import android.view.HapticFeedbackConstants;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.PopupWindow;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

import java.nio.charset.StandardCharsets;
import java.util.HashMap;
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

    private void show(int i, View source, String id) {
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
        if (forma.prop(i, "display").equals("grid")) return new Grid(main, dp(Native.gap(i)));
        if (forma.has(i, "column-gap") && "wrap".equals(forma.prop(i, "flex-wrap")))
            return new Orientation.Wrap(main, dp(Math.round(Forma.number(forma.prop(i, "column-gap")))),
                    dp(Math.round(Forma.number(forma.prop(i, "row-gap")))));
        String tag = decode(Native.tag(i));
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
        if (tag.equals("progress") && forma.has(i, "value"))
            return new ProgressBar(main, null, android.R.attr.progressBarStyleHorizontal);
        if (tag.equals("hr")) {
            View line = new View(main);
            line.setMinimumHeight(dp(1));
            line.setBackgroundColor(material.outline);
            return line;
        }
        return null;
    }

    void field(int i, EditText view) {
        switch (forma.prop(i, "type")) {
            case "email":
                view.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS);
                view.setAutofillHints(View.AUTOFILL_HINT_EMAIL_ADDRESS);
                break;
            case "password":
                view.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD);
                view.setAutofillHints(View.AUTOFILL_HINT_PASSWORD);
                break;
            case "number":
                view.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL
                        | InputType.TYPE_NUMBER_FLAG_SIGNED);
                break;
        }
        String hint = forma.prop(i, "enterkeyhint");
        if (hint.equals("next")) view.setImeOptions(EditorInfo.IME_ACTION_NEXT);
        if (hint.equals("done")) view.setImeOptions(EditorInfo.IME_ACTION_DONE);
        int max = Math.round(Forma.number(forma.prop(i, "maxlength")));
        if (max > 0) view.setFilters(new InputFilter[]{new InputFilter.LengthFilter(max)});
    }

    void attach(int i, View view) {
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
            view.setOnClickListener(v -> open(forma.prop(i, "href")));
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
        if (view instanceof Button && "true".equals(forma.prop(i, "destructive")))
            ((Button)view).setTextColor(forma.color(i, "-exact-system-red"));
        int parent = Native.parent(i);
        if (view instanceof TextView && parent >= 0 && forma.has(parent, "href")) {
            TextView link = (TextView)view;
            link.setTextColor(forma.color(i, "LinkText"));
            link.setPaintFlags(link.getPaintFlags() | Paint.UNDERLINE_TEXT_FLAG);
        }
        if (view instanceof ProgressBar && forma.has(i, "value")) {
            ProgressBar bar = (ProgressBar)view;
            ColorStateList tint = ColorStateList.valueOf(forma.color(i, "AccentColor"));
            bar.setProgressTintList(tint);
            if (bar instanceof SeekBar) ((SeekBar)bar).setThumbTintList(tint);
            else {
                bar.setMax(Math.round(Forma.number(forma.prop(i, "max"))));
                bar.setProgress(Math.round(Forma.number(forma.prop(i, "value"))));
            }
        }
        if (view instanceof Switch && forma.hasAncestorProperty(i, "accent-color")) {
            Switch toggle = (Switch)view;
            int accent = forma.color(i, "AccentColor");
            toggle.setTrackTintList(ColorStateList.valueOf(accent));
        }
        if (view instanceof Material.Mark) ((Material.Mark)view).accent = forma.color(i, "AccentColor");
        if (view instanceof Material.Radio) ((Material.Radio)view).accent = forma.color(i, "AccentColor");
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

    void sync() {
        if (anchor >= 0 && (Native.visible(anchor) == 0 || Native.dialog() >= 0)) dismiss();
        for (;;) {
            String kind = decode(Native.effectKind());
            if (kind.isEmpty()) break;
            String json = decode(Native.effectArgs());
            Native.effectPop();
            try {
                JSONObject args = new JSONObject(json);
                switch (kind) {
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

    // Equal two-column grid with rows sized to their tallest child.
    private static final class Grid extends LinearLayout {
        private final int gap;
        Grid(Context context, int gap) {
            super(context);
            setOrientation(VERTICAL);
            this.gap = gap;
        }

        private int run(int width, boolean layout) {
            int cell = Math.max(0, (width - gap) / 2), y = 0, height = 0, count = 0;
            for (int i = 0; i < getChildCount(); i++) {
                View child = getChildAt(i);
                if (child.getVisibility() == GONE) continue;
                int x = (count % 2) * (cell + gap);
                if (!layout) child.measure(MeasureSpec.makeMeasureSpec(cell, MeasureSpec.EXACTLY),
                        MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED));
                if (count % 2 == 0 && count != 0) {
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
