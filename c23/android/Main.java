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
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.ArrayAdapter;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;

import static android.view.ViewGroup.LayoutParams.MATCH_PARENT;
import static android.view.ViewGroup.LayoutParams.WRAP_CONTENT;
import static dev.exact.c23.Native.decode;

public final class Main extends Activity {
    private View[] views;
    private Material material;
    private boolean refreshing;
    private Runnable unregisterBack;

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
        // Stack absolutely positioned pages on top of the parent's regular
        // row or column. A hidden panel takes no space in the active page.
        boolean[] stacked = new boolean[views.length];
        LinearLayout[] flow = new LinearLayout[views.length];
        for (int i = 1; i < views.length; i++)
            if (Native.absolute(i) != 0) stacked[Native.parent(i)] = true;
        for (int i = 0; i < views.length; i++) {
            int parent = Native.parent(i);
            if (parent >= 0 && views[parent] instanceof Spinner) continue;
            View view = create(i);
            if (view instanceof LinearLayout) {
                flow[i] = (LinearLayout) view;
                if (stacked[i]) {
                    FrameLayout layer = new FrameLayout(this);
                    layer.addView(view, MATCH_PARENT, MATCH_PARENT);
                    view = layer;
                }
            }
            views[i] = view;
            int pad = dp(Native.padding(i));
            int top = dp(Native.paddingTop(i));
            if (pad > 0 || top > 0) view.setPadding(pad, top, pad, pad);
            if ((Native.minZero(i) & 1) != 0) view.setMinimumWidth(0);
            if ((Native.minZero(i) & 2) != 0) view.setMinimumHeight(0);
            if (view instanceof TextView && Native.fontSize(i) > 0)
                ((TextView) view).setTextSize(TypedValue.COMPLEX_UNIT_DIP, Native.fontSize(i));
            int height = Native.fullHeight(i) != 0 ? MATCH_PARENT : WRAP_CONTENT;
            if (Native.height(i) > 0) height = dp(Native.height(i));
            if (parent < 0) {
                int width = Native.width(i) > 0 ? dp(Native.width(i)) : MATCH_PARENT;
                page.addView(view, width, height);
            } else if (Native.absolute(i) != 0) {
                ((FrameLayout) views[parent]).addView(view, MATCH_PARENT, MATCH_PARENT);
            } else {
                LinearLayout container = flow[parent];
                boolean row = container.getOrientation() == LinearLayout.HORIZONTAL;
                int grow = Native.flex(i);
                int w = row || Native.start(parent) != 0 ? WRAP_CONTENT : MATCH_PARENT;
                if (Native.fullWidth(i) != 0) w = MATCH_PARENT;
                if (row && grow > 0) w = 0;
                if (Native.width(i) > 0) w = dp(Native.width(i));
                if (row && Native.start(parent) == 0 && height == WRAP_CONTENT) height = MATCH_PARENT;
                if (container instanceof RadioGroup) {
                    container.addView(view, new RadioGroup.LayoutParams(WRAP_CONTENT, WRAP_CONTENT, 1));
                } else if (container instanceof Material.TopBar && Native.heading(i) != 0) {
                    container.addView(view, new LinearLayout.LayoutParams(0, WRAP_CONTENT, 1));
                } else {
                    container.addView(view, new LinearLayout.LayoutParams(w, height, grow));
                }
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

    private void up() {
        if (Native.back() != 0) refresh();
    }

    // Leave Android's normal task-level Back behavior in place at the root.
    private void syncBack(boolean canBack) {
        if (Build.VERSION.SDK_INT < 33) return;
        if (canBack && unregisterBack == null) {
            var dispatcher = getOnBackInvokedDispatcher();
            android.window.OnBackInvokedCallback callback = this::up;
            dispatcher.registerOnBackInvokedCallback(
                    android.window.OnBackInvokedDispatcher.PRIORITY_DEFAULT, callback);
            unregisterBack = () -> dispatcher.unregisterOnBackInvokedCallback(callback);
        } else if (!canBack && unregisterBack != null) {
            unregisterBack.run();
            unregisterBack = null;
        }
    }

    @SuppressWarnings("deprecation")
    @Override public void onBackPressed() {
        if (Native.canBack() != 0) up();
        else super.onBackPressed();
    }

    @Override public void onDestroy() {
        syncBack(false);
        super.onDestroy();
    }

    private void commit(int i, Material.Field field) {
        if (refreshing || !field.edited) return;
        field.edited = false;
        Native.input(i, field.getText().toString().getBytes(StandardCharsets.UTF_8));
        refresh();
    }

    private View create(int i) {
        TextView text;
        switch (Native.kind(i)) {
            case Native.COLUMN:
            case Native.ROW:
                if ("select".equals(decode(Native.tag(i)))) return new Spinner(this);
                if ("header".equals(decode(Native.tag(i)))) return material.new TopBar(this::up);
                if ("tablist".equals(decode(Native.role(i)))) return material.new NavigationBar();
                boolean segments = "radiogroup".equals(decode(Native.role(i)));
                LinearLayout box = segments ? new RadioGroup(this) : new LinearLayout(this);
                if (segments) box.setMeasureWithLargestChildEnabled(true);
                box.setOrientation(Native.kind(i) == Native.ROW
                        ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
                return box;
            case Native.INPUT:
                Material.Field field = material.new Field();
                if ("textarea".equals(decode(Native.tag(i)))) {
                    field.setSingleLine(false);
                    field.setGravity(Gravity.TOP | Gravity.START);
                    field.setVerticalScrollBarEnabled(true);
                }
                boolean onCommit = Native.commitOnly(i) != 0;
                field.setOnFocusChangeListener((v, focused) -> {
                    if (!focused) commit(i, field);
                    field.label(decode(Native.placeholder(i)));
                });
                field.setOnEditorActionListener((v, action, event) -> {
                    commit(i, field);
                    return false; // Let Android move focus or dismiss the keyboard.
                });
                field.addTextChangedListener(new TextWatcher() {
                    public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
                    public void onTextChanged(CharSequence s, int start, int before, int count) {}
                    public void afterTextChanged(Editable value) {
                        if (refreshing) return;
                        field.edited = true;
                        if (!onCommit) commit(i, field);
                    }
                });
                text = field;
                break;
            case Native.BUTTON:
            case Native.TOGGLE:
                if (Native.kind(i) == Native.BUTTON) {
                    String role = decode(Native.role(i));
                    text = "tab".equals(role) ? material.new Tab(decode(Native.icon(i)))
                            : "radio".equals(role) ? material.new Segment()
                            : material.button(decode(Native.buttonStyle(i)), decode(Native.icon(i)),
                                    decode(Native.text(i)).isEmpty(), Native.pressed(i));
                } else if (Native.radio(i) != 0) text = material.new Radio();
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
                    int parent = Native.parent(i);
                    if (parent >= 0 && views[parent] instanceof Material.TopBar)
                        ((Material.TopBar) views[parent]).title(text);
                    else {
                        text.setTypeface(Typeface.DEFAULT_BOLD);
                        text.setTextSize(level == 1 ? 28 : level == 2 ? 22 : 18);
                    }
                }
                break;
            default:
                throw new IllegalStateException("Unsupported Exact node " + i);
        }
        return text;
    }

    // Each option belongs to its Spinner's adapter instead of the parent layout.
    private void options(Spinner spinner, int i) {
        ArrayList<String> choices = new ArrayList<>();
        for (int j = i + 1; j < views.length && Native.parent(j) == i; j++) {
            if (Native.visible(j) != 0) choices.add(decode(Native.text(j)));
        }
        boolean changed = spinner.getAdapter() == null || spinner.getCount() != choices.size();
        for (int j = 0; !changed && j < choices.size(); j++)
            changed = !choices.get(j).equals(spinner.getItemAtPosition(j));
        if (!changed) return;
        var adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_item, choices);
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        spinner.setAdapter(adapter);
    }

    private void refresh() {
        refreshing = true;
        boolean canBack = Native.canBack() != 0;
        syncBack(canBack);
        boolean[] hasChild = new boolean[views.length];
        for (int i = 0; i < views.length; i++) {
            View view = views[i];
            if (view == null) continue;
            boolean shown = Native.visible(i) != 0;
            view.setVisibility(shown ? View.VISIBLE : View.GONE);
            // findViewWithTag also visits hidden views. Only expose live testIds.
            String id = shown ? decode(Native.id(i)) : "";
            if (shown && id.isEmpty()) id = decode(Native.domId(i));
            view.setTag(id.isEmpty() ? null : id);
            if (!shown) continue;
            int parent = Native.parent(i);
            if (parent >= 0 && Native.absolute(i) == 0) {
                int gap = hasChild[parent] ? dp(Native.gap(parent)) : 0;
                if (hasChild[parent] && view instanceof Material.Segment) gap -= dp(1);
                if (hasChild[parent] && view instanceof Material.Tab && gap == 0) gap = dp(8);
                hasChild[parent] = true;
                LinearLayout.LayoutParams lp = (LinearLayout.LayoutParams) view.getLayoutParams();
                boolean row = Native.kind(parent) == Native.ROW;
                int top = dp(Native.marginTop(i)) + (row ? 0 : gap);
                if ((row && lp.getMarginStart() != gap) || lp.topMargin != top) {
                    if (row) lp.setMarginStart(gap);
                    lp.topMargin = top;
                    view.setLayoutParams(lp);
                }
            }
            view.setEnabled(Native.disabled(i) == 0);
            String label = decode(Native.label(i));
            view.setContentDescription(label.isEmpty() ? null : label);
            if (view instanceof Material.TopBar) ((Material.TopBar) view).update(canBack);
            if (view instanceof Material.Tab) view.setSelected(Native.selected(i) != 0);
            if (view instanceof Spinner) options((Spinner) view, i);
            if (view instanceof TextView) {
                TextView text = (TextView) view;
                String value = decode(Native.text(i));
                // Keep the active IME span and cursor when the event echoes the edit.
                boolean editing = text instanceof Material.Field && ((Material.Field) text).edited;
                if (!editing && !TextUtils.equals(value, text.getText())) {
                    text.setText(value);
                    if (text instanceof EditText) ((EditText) text).setSelection(text.length());
                }
                if (text instanceof Material.Field) ((Material.Field) text).label(decode(Native.placeholder(i)));
                if (text instanceof CompoundButton) ((CompoundButton) text).setChecked(Native.checked(i) != 0);
                if (text instanceof Material.Segment) ((Material.Segment) text).update();
                if (text instanceof Material.IconButton) ((Material.IconButton) text).update(Native.pressed(i));
            }
        }
        refreshing = false;
    }
}
