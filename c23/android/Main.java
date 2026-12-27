package dev.exact.c23;

import android.app.Activity;
import android.content.res.Configuration;
import android.graphics.Insets;
import android.graphics.Typeface;
import android.os.Build;
import android.os.Bundle;
import android.text.Editable;
import android.text.TextUtils;
import android.text.TextWatcher;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;
import java.nio.charset.StandardCharsets;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

public final class Main extends Activity {
    private View[] views;
    private Material material;
    private boolean refreshing;

    @SuppressWarnings("deprecation") // Apps targeting SDK 35 already draw edge to edge on Android 15.
    @Override public void onCreate(Bundle saved) {
        int mode = getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK;
        boolean dark = mode == Configuration.UI_MODE_NIGHT_YES;
        setTheme(dark ? android.R.style.Theme_Material_NoActionBar
                      : android.R.style.Theme_Material_Light_NoActionBar);
        super.onCreate(saved);
        if (Build.VERSION.SDK_INT < 35) getWindow().setDecorFitsSystemWindows(false);
        ScrollView page = new ScrollView(this);
        material = new Material(this, dark);
        page.setBackgroundColor(material.surface);
        page.setFillViewport(true);
        page.setOnApplyWindowInsetsListener((v, system) -> {
            Insets safe = system.getInsets(WindowInsets.Type.systemBars()
                    | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime());
            v.setPadding(safe.left, safe.top, safe.right, safe.bottom);
            return system;
        });

        views = new View[Native.count()];
        for (int i = 0; i < views.length; i++) {
            View view = views[i] = create(i);
            int pad = dp(Native.padding(i));
            if (pad > 0) view.setPadding(pad, pad, pad, pad);
            int parent = Native.parent(i);
            if (parent < 0) {
                page.addView(view, MATCH_PARENT, WRAP_CONTENT);
            } else {
                boolean row = Native.kind(parent) == Native.ROW;
                int grow = Native.flex(i);
                int w = row || Native.start(parent) != 0 ? WRAP_CONTENT : MATCH_PARENT;
                if (row && grow > 0) w = 0;
                if (Native.width(i) > 0) w = dp(Native.width(i));
                ((LinearLayout) views[parent]).addView(view,
                        new LinearLayout.LayoutParams(w, WRAP_CONTENT, grow));
            }
        }
        refresh();
        setContentView(page);
        int lightBars = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
                | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
        getWindow().getInsetsController().setSystemBarsAppearance(dark ? 0 : lightBars, lightBars);
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private View create(int i) {
        TextView text;
        switch (Native.kind(i)) {
            case Native.COLUMN:
            case Native.ROW:
                LinearLayout box = new LinearLayout(this);
                box.setOrientation(Native.kind(i) == Native.ROW
                        ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
                return box;
            case Native.INPUT:
                EditText field = material.new Field();
                field.addTextChangedListener(new TextWatcher() {
                    public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
                    public void onTextChanged(CharSequence s, int start, int before, int count) {}
                    public void afterTextChanged(Editable value) {
                        if (refreshing) return;
                        Native.input(i, value.toString().getBytes(StandardCharsets.UTF_8));
                        refresh();
                    }
                });
                text = field;
                break;
            case Native.BUTTON:
            case Native.TOGGLE:
                if (Native.kind(i) == Native.BUTTON) text = material.button(decode(Native.buttonStyle(i)));
                else text = Native.isSwitch(i) != 0 ? new Switch(this) : material.new Mark();
                text.setOnClickListener(v -> {
                    Native.press(i);
                    refresh();
                });
                break;
            case Native.TEXT:
                text = new TextView(this);
                text.setTextColor(material.ink);
                text.setTextSize(16);
                int level = Native.heading(i);
                if (level > 0) {
                    text.setAccessibilityHeading(true);
                    text.setTypeface(Typeface.DEFAULT_BOLD);
                    text.setTextSize(level == 1 ? 28 : level == 2 ? 22 : 18);
                }
                break;
            default:
                throw new IllegalStateException("Unsupported Exact node " + i);
        }
        return text;
    }

    private void refresh() {
        refreshing = true;
        boolean[] hasChild = new boolean[views.length];
        for (int i = 0; i < views.length; i++) {
            View view = views[i];
            boolean shown = Native.visible(i) != 0;
            view.setVisibility(shown ? View.VISIBLE : View.GONE);
            // findViewWithTag also visits hidden views. Only expose live testIds.
            String id = shown ? decode(Native.id(i)) : "";
            view.setTag(id.isEmpty() ? null : id);
            if (!shown) continue;
            int parent = Native.parent(i);
            if (parent >= 0) {
                int gap = hasChild[parent] ? dp(Native.gap(parent)) : 0;
                hasChild[parent] = true;
                LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams) view.getLayoutParams();
                boolean row = Native.kind(parent) == Native.ROW;
                if ((row ? lp.getMarginStart() : lp.topMargin) != gap) {
                    if (row) lp.setMarginStart(gap);
                    else lp.topMargin = gap;
                    view.setLayoutParams(lp);
                }
            }
            view.setEnabled(Native.disabled(i) == 0);
            String label = decode(Native.label(i));
            view.setContentDescription(label.isEmpty() ? null : label);
            if (view instanceof TextView) {
                TextView text = (TextView) view;
                String value = decode(Native.text(i));
                // Keep the active IME span and cursor when the event echoes the edit.
                if (!TextUtils.equals(value, text.getText())) {
                    text.setText(value);
                    if (text instanceof EditText) ((EditText) text).setSelection(text.length());
                }
                if (text instanceof Material.Field) ((Material.Field) text).label(decode(Native.placeholder(i)));
                if (text instanceof CompoundButton) ((CompoundButton) text).setChecked(Native.checked(i) != 0);
            }
        }
        refreshing = false;
    }
}
