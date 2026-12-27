package dev.exact.c23;

import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.EditorInfo;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.EditText;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;

import org.junit.Test;
import org.junit.runner.RunWith;
import org.robolectric.Robolectric;
import org.robolectric.RobolectricTestRunner;
import org.robolectric.annotation.Config;

import static org.junit.Assert.*;

@RunWith(RobolectricTestRunner.class)
@Config(manifest = Config.NONE, sdk = 35)
public final class Widgets {
    @Test public void originalContract() {
        var activity = Robolectric.buildActivity(Main.class).setup();
        try {
            ViewGroup content = activity.get().findViewById(android.R.id.content);
            ScrollView scroll = (ScrollView) content.getChildAt(0);
            View root = scroll.getChildAt(0);
            String contract = System.getProperty("contract");
            switch (contract) {
                case "hello":
                    assertEquals("Hello world", ((TextView) root).getText().toString());
                    break;
                case "counter":
                    counter(root);
                    break;
                case "input-change":
                    input(root);
                    break;
                case "testid-dynamic":
                    dynamicIds(root);
                    break;
                case "when-else":
                    visibility(root);
                    break;
                case "select-walk-fixture":
                    selectWalk(root);
                    break;
                case "windows-desk":
                    windowsDesk(root);
                    break;
                case "material-specimens":
                    TextView intro = (TextView) ((ViewGroup) root).getChildAt(0);
                    assertEquals("Launch with x_plan naming a specimen's plan.", intro.getText());
                    break;
                case "navigation-bar":
                    navigation(root);
                    break;
                case "top-app-bar":
                case "top-app-bar-up":
                    topBar(activity.get(), root, contract.endsWith("-up"));
                    break;
                case "checkbox-checked":
                case "checkbox-unchecked":
                    CheckBox mark = root.findViewWithTag("specimen");
                    assertEquals(contract.equals("checkbox-checked"), mark.isChecked());
                    assertEquals("Done", mark.getContentDescription());
                    assertEquals(ViewGroup.LayoutParams.WRAP_CONTENT, mark.getLayoutParams().width);
                    break;
                case "text-field-disabled":
                case "text-field-empty":
                case "text-field-filled":
                case "text-field-focused":
                    field(root, contract);
                    break;
                case "filled-button":
                case "filled-button-disabled":
                case "outlined-button":
                case "text-button":
                case "tonal-button":
                case "tonal-button-disabled":
                    button(root.findViewWithTag("specimen"), contract);
                    break;
                case "radio-selected":
                case "radio-unselected":
                    RadioButton radio = root.findViewWithTag("specimen");
                    assertEquals(contract.equals("radio-selected"), radio.isChecked());
                    assertEquals("Choice", radio.getContentDescription());
                    break;
                case "segmented-buttons":
                    segments(root.findViewWithTag("specimen"));
                    break;
                case "icon-button":
                case "icon-button-outlined":
                case "icon-button-tonal":
                case "icon-toggle-checked":
                case "filled-button-icon":
                case "text-button-icon":
                    icon(root.findViewWithTag("specimen"), contract);
                    break;
                default:
                    fail("Unknown Contract");
            }
        } finally {
            activity.pause().stop().destroy();
        }
    }

    private static void counter(View root) {
        TextView message = root.findViewWithTag("msg");
        Button inc = root.findViewWithTag("inc");
        Button add = root.findViewWithTag("add");
        assertEquals("hi: 0 (0)", message.getText());
        assertEquals("Inc", inc.getText());
        assertEquals("Add", add.getText());
        inc.performClick();
        assertEquals("hi: 1 (2)", message.getText());
        add.performClick();
        assertEquals("hi!: 7 (14)", message.getText());
    }

    // Match the logical viewport of host/android/reference/specimens.json.
    private static int dp(View root, int points) {
        return Math.round(points * root.getResources().getDisplayMetrics().density);
    }

    private static void layout(View root) {
        int width = dp(root, 443), height = dp(root, 986);
        root.measure(View.MeasureSpec.makeMeasureSpec(width, View.MeasureSpec.EXACTLY),
                View.MeasureSpec.makeMeasureSpec(height, View.MeasureSpec.EXACTLY));
        root.layout(0, 0, width, height);
    }

    private static void navigation(View root) {
        Material.NavigationBar bar = root.findViewWithTag("specimen");
        assertEquals(3, bar.getChildCount());
        String[] panels = {"home", "starred", "settings"};
        String[] names = {"Home", "Starred", "Settings"};
        for (int selected : new int[] {0, 2, 1, 0}) {
            if (selected != 0 || bar.getChildAt(1).isSelected()) bar.getChildAt(selected).performClick();
            layout(root);
            assertEquals(root.getHeight(), bar.getBottom());
            assertEquals(dp(root, 80), bar.getHeight());
            for (int i = 0; i < names.length; i++) {
                Material.Tab tab = (Material.Tab) bar.getChildAt(i);
                assertEquals(names[i], tab.getText().toString());
                assertEquals(selected == i, tab.isSelected());
                assertEquals(selected == i, tab.createAccessibilityNodeInfo().isSelected());
                if (i > 0) assertEquals(dp(root, 8), tab.getLeft() - bar.getChildAt(i - 1).getRight());
                View page = root.findViewWithTag("panel-" + panels[i]);
                if (selected == i) {
                    assertNotNull(page);
                    assertEquals(root.getWidth(), page.getWidth());
                    assertEquals(bar.getTop(), page.getHeight());
                } else assertNull(page);
            }
        }
    }

    private static Material.TopBar visibleBar(View view) {
        if (view.getVisibility() != View.VISIBLE) return null;
        if (view instanceof Material.TopBar) return (Material.TopBar) view;
        if (view instanceof ViewGroup) {
            ViewGroup group = (ViewGroup) view;
            for (int i = 0; i < group.getChildCount(); i++) {
                Material.TopBar bar = visibleBar(group.getChildAt(i));
                if (bar != null) return bar;
            }
        }
        return null;
    }

    private static void topBar(Main activity, View root, boolean pushed) {
        layout(root);
        Material.TopBar library = visibleBar(root);
        assertNotNull(library);
        assertEquals(dp(root, 64), library.getHeight());
        assertEquals(root.getWidth(), library.getWidth());
        assertEquals(View.GONE, library.getChildAt(0).getVisibility());
        TextView title = (TextView) library.getChildAt(1);
        assertTrue(title.isAccessibilityHeading());
        assertEquals("Library", title.getText());
        assertEquals(dp(root, 16), title.getLeft() + title.getPaddingLeft());
        assertEquals(0, Native.canBack());
        if (!pushed) return;
        for (boolean viaButton : new boolean[] {true, false}) {
            root.findViewWithTag("push").performClick();
            layout(root);
            assertNull(root.findViewWithTag("push"));
            Material.TopBar detail = visibleBar(root);
            assertEquals(dp(root, 64), detail.getHeight());
            TextView heading = (TextView) detail.getChildAt(1);
            assertEquals("Detail", heading.getText());
            assertEquals(dp(root, 56), heading.getLeft() + heading.getPaddingLeft());
            View up = detail.getChildAt(0);
            assertEquals(View.VISIBLE, up.getVisibility());
            assertEquals(dp(root, 48), up.getWidth());
            assertEquals("Back", up.getContentDescription());
            assertEquals(1, Native.canBack());
            if (viaButton) up.performClick();
            else activity.onBackPressed();
            assertEquals(0, Native.canBack());
            assertSame(library, visibleBar(root));
            assertFalse(activity.isFinishing());
        }
    }

    private static void input(View root) {
        EditText first = root.findViewWithTag("first");
        EditText last = root.findViewWithTag("last");
        TextView full = root.findViewWithTag("full");
        TextView meta = root.findViewWithTag("meta");
        assertTrue(first.requestFocus());
        first.setText("Ada");
        assertEquals("", full.getText());
        assertTrue(last.requestFocus());
        assertEquals("Ada", full.getText());
        last.setText("Lovelace");
        assertEquals("Ada", full.getText());
        last.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("Ada Lovelace", full.getText());
        assertEquals("last 2", meta.getText());

        first.requestFocus();
        first.setText("Vitória 🚂");
        first.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("Vitória 🚂 Lovelace", full.getText());
        // Rejected edits must also restore the field the user sees.
        first.setText("🚂".repeat(256));
        first.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("Vitória 🚂", first.getText().toString());
        assertEquals("last 3", meta.getText());
        last.setText("");
        last.onEditorAction(EditorInfo.IME_ACTION_DONE);
        first.setText("");
        first.onEditorAction(EditorInfo.IME_ACTION_DONE);
        assertEquals("", full.getText());
        assertEquals("last 5", meta.getText());
    }

    private static void dynamicIds(View root) {
        TextView hits = root.findViewWithTag("hits");
        View first = root.findViewWithTag("btn-a");
        first.performClick();
        assertEquals("1", hits.getText());
        root.findViewWithTag("flip").performClick();
        assertSame(first, root.findViewWithTag("btn-b"));
        root.findViewWithTag("btn-a").performClick();
        first.performClick();
        assertEquals("121", hits.getText());
    }

    private static void visibility(View root) {
        TextView zero = root.findViewWithTag("zero");
        Button inc = root.findViewWithTag("inc");
        assertEquals("zero", zero.getText());
        assertNull(root.findViewWithTag("nonzero"));
        assertNull(root.findViewWithTag("reset"));
        inc.performClick();
        assertEquals(View.GONE, zero.getVisibility());
        assertNull(root.findViewWithTag("zero"));
        assertEquals("n=1", root.<TextView>findViewWithTag("nonzero").getText());
        assertEquals("few", root.<TextView>findViewWithTag("few").getText());
        Button reset = root.findViewWithTag("reset");
        assertEquals(View.VISIBLE, reset.getVisibility());
        inc.performClick();
        assertEquals(View.GONE, reset.getVisibility());
        assertNull(root.findViewWithTag("reset"));
        inc.performClick();
        assertEquals("many", root.<TextView>findViewWithTag("many").getText());
        assertNull(root.findViewWithTag("few"));
        root.findViewWithTag("reset").performClick();
        assertEquals(View.VISIBLE, zero.getVisibility());
        assertEquals("zero", root.<TextView>findViewWithTag("zero").getText());
        assertNull(root.findViewWithTag("nonzero"));
    }

    private static void selectWalk(View root) {
        float density = root.getResources().getDisplayMetrics().density;
        assertEquals("root", root.getTag());
        assertEquals(ViewGroup.LayoutParams.MATCH_PARENT, root.getLayoutParams().width);
        assertEquals(Math.round(240 * density), root.getPaddingTop());
        assertEquals(Math.round(4 * density), root.getPaddingLeft());
        View post = root.findViewWithTag("post");
        View inner = post.findViewWithTag("card-inner");
        assertEquals(Math.round(2 * density), inner.getPaddingTop());
        assertEquals("body", inner.<TextView>findViewWithTag("body").getText());
        assertEquals("g", inner.<TextView>findViewWithTag("glyph").getText());
        View frame = root.findViewWithTag("frame");
        assertEquals("panel fill", frame.<TextView>findViewWithTag("panel-fill").getText());
        View other = root.findViewWithTag("outer").findViewWithTag("card-inner");
        assertNotSame(inner, other);
        assertEquals("wrapped", other.<TextView>findViewWithTag("wrapped").getText());
    }

    private static void field(View root, String contract) {
        EditText field = root.findViewWithTag("specimen");
        float density = field.getResources().getDisplayMetrics().density;
        assertEquals(!contract.equals("text-field-disabled"), field.isEnabled());
        assertEquals(Math.round(280 * density), field.getLayoutParams().width);
        assertEquals(Math.round(56 * density), field.getMinHeight());
        boolean empty = contract.equals("text-field-empty");
        assertEquals(empty ? "" : "Moby-Dick", field.getText().toString());
        root.setFocusableInTouchMode(true);
        assertTrue(root.requestFocus());
        if (contract.equals("text-field-focused")) assertTrue(field.requestFocus());
        assertEquals(contract.equals("text-field-focused"), field.hasFocus());
        if (empty) assertEquals("Title", field.getHint());
        assertEquals(Math.round((empty ? 8 : 24) * density), field.getPaddingTop());
    }

    private static void button(Button button, String contract) {
        boolean disabled = contract.endsWith("-disabled");
        boolean tonal = contract.startsWith("tonal-");
        float density = button.getResources().getDisplayMetrics().density;
        assertEquals(!disabled, button.isEnabled());
        assertEquals("Save", button.getText());
        assertEquals(Math.round(40 * density), button.getMinHeight());
        int side = contract.equals("text-button") ? 12 : 24;
        assertEquals(Math.round(side * density), button.getPaddingStart());
        RippleDrawable ripple = (RippleDrawable) button.getBackground();
        GradientDrawable pill = (GradientDrawable) ripple.getDrawable(0);
        int background = pill.getColor().getColorForState(button.getDrawableState(), 0);
        boolean filled = tonal || contract.startsWith("filled-");
        int alpha = disabled ? (tonal ? 31 : 26) : filled ? 255 : 0;
        assertEquals(alpha, Color.alpha(background));
    }

    private static void segments(RadioGroup group) {
        assertEquals("Choice", group.getContentDescription());
        assertEquals(3, group.getChildCount());
        group.measure(View.MeasureSpec.UNSPECIFIED, View.MeasureSpec.UNSPECIFIED);
        String[] names = {"One", "Two", "Three"};
        for (int i = 0; i < names.length; i++) {
            RadioButton item = (RadioButton) group.getChildAt(i);
            assertEquals(names[i], item.getText().toString());
            assertEquals(i == 1, item.isChecked());
            assertEquals(i == 1, item.getCompoundDrawablesRelative()[0] != null);
            assertEquals(group.getChildAt(0).getMeasuredWidth(), item.getMeasuredWidth());
        }
    }

    private static void icon(Button button, String contract) {
        float density = button.getResources().getDisplayMetrics().density;
        boolean titled = contract.endsWith("-icon");
        var glyph = button.getCompoundDrawablesRelative()[0];
        assertNotNull(glyph);
        assertEquals(Math.round((titled ? 18 : 24) * density), glyph.getBounds().width());
        if (titled) {
            assertEquals("Add", button.getText());
            assertEquals(Math.round(8 * density), button.getCompoundDrawablePadding());
        } else {
            assertEquals("Add", button.getContentDescription());
            assertEquals(Math.round(40 * density), button.getMinWidth());
            boolean toggle = contract.equals("icon-toggle-checked");
            var info = button.createAccessibilityNodeInfo();
            assertEquals(toggle, info.isCheckable());
            assertEquals(toggle, info.isChecked());
        }
    }

    private static void windowsDesk(View root) {
        TextView status = root.findViewWithTag("status");
        EditText title = root.findViewWithTag("title");
        EditText body = root.findViewWithTag("body");
        CheckBox pin = root.findViewWithTag("pin");
        Spinner font = root.findViewWithTag("font");
        assertEquals(3, font.getCount());
        assertEquals("Consolas", font.getItemAtPosition(1));
        assertEquals("Welcome to Windows Desk", title.getText().toString());
        assertEquals("Ready", status.getText());
        assertFalse(body.isSingleLine());
        assertTrue(title.isSingleLine());
        float density = root.getResources().getDisplayMetrics().density;
        View sidebar = (View) root.findViewWithTag("samples").getParent();
        assertEquals(Math.round(210 * density), sidebar.getLayoutParams().width);
        assertEquals(Math.round(38 * density), title.getLayoutParams().height);

        root.findViewWithTag("checklist").performClick();
        assertEquals("Today's checklist", title.getText().toString());
        assertTrue(body.getText().toString().contains("TODAY"));
        font.setSelection(1);
        body.setText("Pão\nCafé");
        assertEquals("Unsaved changes", status.getText());
        pin.performClick();
        assertTrue(pin.isChecked());
        assertEquals("Pão\nCafé", body.getText().toString());
        assertEquals(1, font.getSelectedItemPosition());
        root.findViewWithTag("new").performClick();
        assertEquals("Untitled", title.getText().toString());
        assertEquals("", body.getText().toString());
        assertEquals("Ready", status.getText());
        assertFalse(pin.isChecked());
    }
}
